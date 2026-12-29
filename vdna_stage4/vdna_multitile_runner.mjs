// vDNA-Lang Stage 4 Zero-Import Multi-Tile WASM Runner & RS(32,28) Fault-Healing Harness
// Enforces: WebAssembly.Module.imports(mod).length === 0, zero-float receipts (T-06),
// and canonical JS-safe integer folding (< 2^53).

import fs from "fs";
import path from "path";
import { fileURLToPath } from "url";
import {
  canonicalJson,
  rawJsonHasFloatToken,
  rawJsonHasUnsafeJsIntToken,
  verifyReceiptRaw,
} from "./vdna_audit.mjs";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
export const DEFAULT_WASM_PATH = path.join(__dirname, "vdna_multitile_v4.wasm");

export const MT_OP_Q16_AFFINE = 1;
export const MT_OP_SYLVESTER_FWHT = 2;
export const MT_OP_TILE_CARRY_CONV = 3;
export const MT_OP_TERNARY_MIX = 4;
export const MT_OP_FEISTEL_2I_SEAL = 5;

export const MT_STATUS_OK = 0;
export const MT_STATUS_UNHEALABLE_ECC = 3;

export async function loadMultiTileWasm(wasmPath = DEFAULT_WASM_PATH) {
  const wasmBytes = fs.readFileSync(wasmPath);
  const wasmMod = await WebAssembly.compile(wasmBytes);
  const imports = WebAssembly.Module.imports(wasmMod);
  if (imports.length !== 0) {
    throw new Error(`ZERO_IMPORT_VIOLATION: expected 0 imports, got ${imports.length}`);
  }
  const instance = await WebAssembly.instantiate(wasmMod, {});
  return {
    wasmBytesLength: wasmBytes.length,
    importCount: imports.length,
    exports: instance.exports,
  };
}

export function packRawMultiTilePacket({ width, stages, inputVec, initL = 11, initR = 29 }) {
  if (!Number.isInteger(width) || width <= 0 || width > 2048) {
    throw new RangeError(`invalid width: ${width}`);
  }
  if (!Array.isArray(stages) || stages.length === 0 || stages.length > 16) {
    throw new RangeError("stages must be a non-empty array of length <= 16");
  }
  if (!Array.isArray(inputVec) || inputVec.length !== width) {
    throw new RangeError("inputVec length must equal width");
  }
  const payloadBytes = 24 + stages.length * 16 + width * 4;
  const buf = new ArrayBuffer(payloadBytes);
  const dv = new DataView(buf);
  dv.setUint8(0, 0x76); // 'v'
  dv.setUint8(1, 0x4d); // 'M'
  dv.setUint8(2, 0x54); // 'T'
  dv.setUint8(3, 0x34); // '4'
  dv.setUint16(4, 1, true);
  dv.setUint16(6, 0, true);
  dv.setUint32(8, width, true);
  dv.setUint32(12, stages.length, true);
  dv.setUint32(16, payloadBytes, true);
  dv.setUint8(20, initL % 120);
  dv.setUint8(21, initR % 120);
  dv.setUint16(22, 0, true);

  let off = 24;
  for (const st of stages) {
    dv.setUint32(off, st.opcode >>> 0, true);
    dv.setInt32(off + 4, st.param0 | 0, true);
    dv.setInt32(off + 8, st.param1 | 0, true);
    dv.setUint32(off + 12, st.seed >>> 0, true);
    off += 16;
  }
  for (let i = 0; i < width; i++) {
    dv.setInt32(off + i * 4, inputVec[i] | 0, true);
  }
  return new Uint8Array(buf);
}

export async function runMultiTileWasmSpec(spec, wasmPath = DEFAULT_WASM_PATH) {
  const { wasmBytesLength, importCount, exports: ex } = await loadMultiTileWasm(wasmPath);
  const mem = new Uint8Array(ex.memory.buffer);
  const dvMem = new DataView(ex.memory.buffer);

  let rawPacket;
  let rsStreamBytes;
  if (typeof spec.rs_stream_hex === "string") {
    const rsBytes = Buffer.from(spec.rs_stream_hex, "hex");
    const inPtr = ex.vdna_mt_in_buf_ptr() >>> 0;
    mem.set(rsBytes, inPtr);
    rsStreamBytes = rsBytes.length;
    rawPacket = { length: spec.raw_len >>> 0 };
  } else {
    rawPacket = packRawMultiTilePacket({
      width: spec.width,
      stages: spec.stages,
      inputVec: spec.input_vec,
      initL: spec.init_L ?? 11,
      initR: spec.init_R ?? 29,
    });
    const rawPtr = ex.vdna_mt_raw_buf_ptr() >>> 0;
    mem.set(rawPacket, rawPtr);
    rsStreamBytes = ex.vdna_mt_rs_encode_raw_buf(rawPacket.length) >>> 0;

    // Optional live byte-corruption fault injection directly in WASM linear memory
    const inPtr = ex.vdna_mt_in_buf_ptr() >>> 0;
    const faults = Array.isArray(spec.faults) ? spec.faults : [];
    for (const f of faults) {
      const blk = f.block | 0;
      const pos = f.offset | 0;
      const xorMask = f.xor & 0xff;
      const byteIdx = blk * 32 + pos;
      if (byteIdx >= 0 && byteIdx < rsStreamBytes) {
        mem[inPtr + byteIdx] ^= xorMask;
      }
    }
  }

  // Execute the entire wide (>32-slot) multi-tile layer + RS(32,28) healing in ONE zero-import WASM call!
  const rc = ex.vdna_mt_exec_rs_buf(rsStreamBytes, rawPacket.length) >>> 0;
  const resPtr = ex.vdna_mt_result_ptr() >>> 0;
  const outPtr = ex.vdna_mt_out_vec_ptr() >>> 0;

  const status = dvMem.getUint32(resPtr + 0, true);
  const width = dvMem.getUint32(resPtr + 4, true);
  const tileCount = dvMem.getUint32(resPtr + 8, true);
  const stagesExecuted = dvMem.getUint32(resPtr + 12, true);
  const rsBlocksTotal = dvMem.getUint32(resPtr + 16, true);
  const rsBlocksWithErrors = dvMem.getUint32(resPtr + 20, true);
  const rsBytesHealed = dvMem.getUint32(resPtr + 24, true);
  const rsUnhealableBlocks = dvMem.getUint32(resPtr + 28, true);
  const feistelL = dvMem.getUint32(resPtr + 32, true);
  const feistelR = dvMem.getUint32(resPtr + 36, true);
  const energyInLo = dvMem.getUint32(resPtr + 40, true);
  const energyInHi = dvMem.getUint32(resPtr + 44, true);
  const energyOutLo = dvMem.getUint32(resPtr + 48, true);
  const energyOutHi = dvMem.getUint32(resPtr + 52, true);
  const lineageLo = dvMem.getUint32(resPtr + 56, true);
  const lineageHi = dvMem.getUint32(resPtr + 60, true);
  const shaBytes = mem.slice(resPtr + 64, resPtr + 96);
  const outputSha256 = Array.from(shaBytes)
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");

  const outputVec = [];
  if (status === MT_STATUS_OK) {
    for (let i = 0; i < width; i++) {
      outputVec.push(dvMem.getInt32(outPtr + i * 4, true));
    }
  }

  return {
    contains_float: false,
    wasm_bytes: wasmBytesLength,
    wasm_import_count: importCount,
    status: rc,
    width,
    tile_count: tileCount,
    stages_executed: stagesExecuted,
    rs_stream_bytes: rsStreamBytes,
    rs_blocks_total: rsBlocksTotal,
    rs_blocks_with_errors: rsBlocksWithErrors,
    rs_bytes_healed: rsBytesHealed,
    rs_unhealable_blocks: rsUnhealableBlocks,
    feistel_L: feistelL,
    feistel_R: feistelR,
    energy_in_folded: { hi32: energyInHi, lo32: energyInLo },
    energy_out_folded: { hi32: energyOutHi, lo32: energyOutLo },
    lineage_folded: { hi32: lineageHi, lo32: lineageLo },
    output_sha256: outputSha256,
    output_vec: outputVec,
  };
}

async function cliMain() {
  const mode = process.argv[2] || "exec";
  const chunks = [];
  for await (const ch of process.stdin) chunks.push(ch);
  const rawInput = Buffer.concat(chunks).toString("utf8");

  if (mode === "audit-receipt") {
    if (rawJsonHasFloatToken(rawInput)) {
      console.error("FAIL: float token detected");
      process.exit(2);
    }
    if (rawJsonHasUnsafeJsIntToken(rawInput)) {
      console.error("FAIL: unsafe JS integer > 2^53-1 detected");
      process.exit(3);
    }
    const verdict = await verifyReceiptRaw(rawInput);
    console.log(canonicalJson({ contains_float: false, ...verdict }));
    process.exit(verdict.ok ? 0 : 4);
  }

  const spec = JSON.parse(rawInput);
  const wasmPath = process.argv[3] || DEFAULT_WASM_PATH;
  const out = await runMultiTileWasmSpec(spec, wasmPath);
  const serialized = canonicalJson(out);
  if (rawJsonHasFloatToken(serialized) || rawJsonHasUnsafeJsIntToken(serialized)) {
    console.error("FAIL: zero-float or JS-safe integer guard tripped");
    process.exit(5);
  }
  process.stdout.write(serialized + "\n");
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  cliMain().catch((err) => {
    console.error(String(err));
    process.exit(1);
  });
}
