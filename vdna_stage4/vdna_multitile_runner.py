#!/usr/bin/env python3
"""vDNA-Lang Stage 4 Multi-Tile Zero-Import WASM + RS(32,28) Reference & Capability Runtime.

Provides:
  1. Pure-Python strictly zero-float bit-exact reference implementation of
     `vdna_multitile_v4.c` (Q16.16 ties-to-even affine, Sylvester FWHT,
     cross-tile carry convolution, ternary mixer, reversible 2I-Feistel seal,
     and RS(32,28) GF(2^8) encode/decode with 2-byte error healing & 3-byte
     fail-closed rejection).
  2. Live 0-import WASM execution via `vdna_multitile_runner.mjs` (verifying
     `WebAssembly.Module.imports(mod).length === 0`).
  3. Dual Python (`vdna_audit.py`) + Node (`vdna_audit.mjs`) zero-float receipt
     sealing & auditing (`vdna.receipt.v1`, strictly integer & JS-safe `< 2^53`).
  4. `vl.capability-envelope.v1` entrypoint `run_multitile_wasm_transform`.
"""
from __future__ import annotations

import hashlib
import importlib.util
import json
import pathlib
import shutil
import struct
import subprocess
import sys
from collections.abc import Mapping, Sequence
from typing import Any

_STAGE4_DIR = pathlib.Path(__file__).resolve().parent
_REPO_ROOT = _STAGE4_DIR.parent
_STAGE1_DIR = _REPO_ROOT / "reference" / "stage1"


def _load_local_module(mod_name: str, file_path: pathlib.Path) -> Any:
    spec = importlib.util.spec_from_file_location(mod_name, str(file_path))
    if spec is None or spec.loader is None:
        raise ImportError(f"Cannot load {mod_name} from {file_path}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


vdna_audit = _load_local_module("_vdna_stage4_audit", _STAGE4_DIR / "vdna_audit.py")
vdna_ref = _load_local_module("_vdna_stage1_ref", _STAGE1_DIR / "vdna_ref.py")

MT_TILE_WIDTH = 32
MT_MAX_WIDTH = 2048
MT_MAX_STAGES = 16
MT_RS_N = 32
MT_RS_K = 28

MT_OP_Q16_AFFINE = 1
MT_OP_SYLVESTER_FWHT = 2
MT_OP_TILE_CARRY_CONV = 3
MT_OP_TERNARY_MIX = 4
MT_OP_FEISTEL_2I_SEAL = 5

MT_STATUS_OK = 0
MT_STATUS_ERR_BAD_MAGIC = 1
MT_STATUS_ERR_BAD_WIDTH = 2
MT_STATUS_ERR_UNHEALABLE_ECC = 3
MT_STATUS_ERR_BAD_OPCODE = 4
MT_STATUS_ERR_TRUNCATED = 5
MT_STATUS_ERR_BAD_STAGES = 6
MT_STATUS_ERR_NOT_POW2 = 7

U32_MASK = 0xFFFFFFFF
U64_MASK = 0xFFFFFFFFFFFFFFFF
I32_MIN = -(1 << 31)
I32_MAX = (1 << 31) - 1


def _to_i32(x: int) -> int:
    x &= U32_MASK
    return x - 0x100000000 if x >= 0x80000000 else x


def _fmix64(k: int) -> int:
    k &= U64_MASK
    k ^= k >> 33
    k = (k * 0xFF51AFD7ED558CCD) & U64_MASK
    k ^= k >> 33
    k = (k * 0xC4CEB9FE1A85EC53) & U64_MASK
    k ^= k >> 33
    return k


def _q16_add_sat(a: int, b: int) -> int:
    s = a + b
    if s > I32_MAX:
        return I32_MAX
    if s < I32_MIN:
        return I32_MIN
    return s


def _q16_mul_tie_even(a: int, b: int) -> int:
    return vdna_ref.q16_mul_tie_even(a, b)


def _feistel_fwd(left: int, right: int, key: int) -> tuple[int, int]:
    key &= U32_MASK
    f_idx = (((right * 37) ^ key ^ ((key >> 13) * 17)) & U32_MASK) % 120
    return right, vdna_ref.TWOI_CAYLEY[left][f_idx]


def _slot_weight_q16(seed: int, slot_idx: int, base_scale: int) -> int:
    h = _fmix64(((seed & U32_MASK) << 32) ^ (slot_idx & U32_MASK) ^ 0x51A7E2026)
    jitter = (h & 0x1FFF) - 4096
    return _q16_add_sat(base_scale, jitter)


def _slot_bias_q16(seed: int, slot_idx: int, base_bias: int) -> int:
    h = _fmix64(
        ((seed & U32_MASK) << 32)
        ^ (((slot_idx & U32_MASK) * 0x9E3779B9) & U64_MASK)
        ^ 0xB1A52026
    )
    jitter = (h & 0x7FF) - 1024
    return _q16_add_sat(base_bias, jitter)


def pack_raw_multitile_packet(
    width: int,
    stages: Sequence[Mapping[str, int]],
    input_vec: Sequence[int],
    *,
    init_L: int = 11,
    init_R: int = 29,
) -> bytes:
    if not (1 <= width <= MT_MAX_WIDTH):
        raise ValueError(f"width must be in [1, {MT_MAX_WIDTH}], got {width}")
    if not (1 <= len(stages) <= MT_MAX_STAGES):
        raise ValueError(f"stages count must be in [1, {MT_MAX_STAGES}]")
    if len(input_vec) != width:
        raise ValueError("input_vec length must equal width")
    payload_bytes = 24 + len(stages) * 16 + width * 4
    out = bytearray()
    out += struct.pack(
        "<4sHHIIIBBH",
        b"vMT4",
        1,
        0,
        width,
        len(stages),
        payload_bytes,
        init_L % 120,
        init_R % 120,
        0,
    )
    for st in stages:
        out += struct.pack(
            "<IiiI",
            int(st["opcode"]) & U32_MASK,
            _to_i32(int(st.get("param0", 0))),
            _to_i32(int(st.get("param1", 0))),
            int(st.get("seed", 0)) & U32_MASK,
        )
    for v in input_vec:
        out += struct.pack("<i", _to_i32(int(v)))
    assert len(out) == payload_bytes
    return bytes(out)


def rs32_28_encode_stream(raw_packet: bytes) -> bytes:
    blocks = (len(raw_packet) + MT_RS_K - 1) // MT_RS_K
    padded = raw_packet + b"\x00" * (blocks * MT_RS_K - len(raw_packet))
    out = bytearray()
    for b in range(blocks):
        chunk = padded[b * MT_RS_K : (b + 1) * MT_RS_K]
        out += vdna_ref.rs32_28_encode_block(chunk)
    return bytes(out)


def inject_rs_faults(
    rs_stream: bytes,
    faults: Sequence[Mapping[str, int]],
) -> bytes:
    buf = bytearray(rs_stream)
    for f in faults:
        blk = int(f["block"])
        off = int(f["offset"])
        xor_mask = int(f["xor"]) & 0xFF
        idx = blk * MT_RS_N + off
        if 0 <= idx < len(buf):
            buf[idx] ^= xor_mask
    return bytes(buf)


def execute_multitile_rs_stream_python(
    rs_stream: bytes,
    raw_len: int,
) -> dict[str, Any]:
    """Pure-Python bit-exact mirror of `vdna_mt_execute_rs_stream()` in `vdna_multitile_v4.c`."""
    if raw_len < 24:
        return {"contains_float": False, "status": MT_STATUS_ERR_TRUNCATED, "output_vec": []}
    expected_blocks = (raw_len + MT_RS_K - 1) // MT_RS_K
    if len(rs_stream) < expected_blocks * MT_RS_N:
        return {"contains_float": False, "status": MT_STATUS_ERR_TRUNCATED, "output_vec": []}

    decoded = bytearray()
    blocks_with_errors = 0
    bytes_healed = 0
    unhealable_blocks = 0
    for b in range(expected_blocks):
        blk = rs_stream[b * MT_RS_N : (b + 1) * MT_RS_N]
        healed, errs = vdna_ref.rs32_28_decode_block(blk)
        if errs < 0 or healed is None:
            unhealable_blocks += 1
            decoded += b"\x00" * MT_RS_K
        else:
            if errs > 0:
                blocks_with_errors += 1
                bytes_healed += errs
            decoded += healed

    if unhealable_blocks > 0:
        return {
            "contains_float": False,
            "status": MT_STATUS_ERR_UNHEALABLE_ECC,
            "width": 0,
            "tile_count": 0,
            "stages_executed": 0,
            "rs_stream_bytes": expected_blocks * MT_RS_N,
            "rs_blocks_total": expected_blocks,
            "rs_blocks_with_errors": blocks_with_errors,
            "rs_bytes_healed": bytes_healed,
            "rs_unhealable_blocks": unhealable_blocks,
            "feistel_L": 0,
            "feistel_R": 0,
            "energy_in_folded": {"hi32": 0, "lo32": 0},
            "energy_out_folded": {"hi32": 0, "lo32": 0},
            "lineage_folded": {"hi32": 0, "lo32": 0},
            "output_sha256": "0" * 64,
            "output_vec": [],
        }

    magic, ver, _flags, width, num_stages, payload_bytes, fL, fR, _res = struct.unpack_from(
        "<4sHHIIIBBH", decoded, 0
    )
    if magic != b"vMT4" or ver != 1:
        return {"contains_float": False, "status": MT_STATUS_ERR_BAD_MAGIC, "output_vec": []}
    if width == 0 or width > MT_MAX_WIDTH:
        return {"contains_float": False, "status": MT_STATUS_ERR_BAD_WIDTH, "output_vec": []}
    if num_stages == 0 or num_stages > MT_MAX_STAGES:
        return {"contains_float": False, "status": MT_STATUS_ERR_BAD_STAGES, "output_vec": []}
    needed = 24 + num_stages * 16 + width * 4
    if payload_bytes != needed or needed > raw_len:
        return {"contains_float": False, "status": MT_STATUS_ERR_TRUNCATED, "output_vec": []}

    fL %= 120
    fR %= 120
    stages: list[tuple[int, int, int, int]] = []
    off = 24
    for _ in range(num_stages):
        stages.append(struct.unpack_from("<IiiI", decoded, off))
        off += 16
    vec = [struct.unpack_from("<i", decoded, off + i * 4)[0] for i in range(width)]

    energy_in = sum(v * v for v in vec) & U64_MASK
    lineage = 0x564D543430343156
    tiles = (width + MT_TILE_WIDTH - 1) // MT_TILE_WIDTH

    for s_idx, (opcode, param0, param1, seed) in enumerate(stages):
        if opcode == MT_OP_Q16_AFFINE:
            for t in range(tiles):
                base = t * MT_TILE_WIDTH
                tlen = min(MT_TILE_WIDTH, width - base)
                tile_reg = vec[base : base + tlen]
                for s in range(tlen):
                    idx = base + s
                    w = _slot_weight_q16(seed, idx, param0)
                    b = _slot_bias_q16(seed, idx, param1)
                    prod = _q16_mul_tie_even(w, tile_reg[s])
                    tile_reg[s] = _q16_add_sat(prod, b)
                vec[base : base + tlen] = tile_reg
                lineage = _fmix64(
                    lineage
                    ^ (t << 32)
                    ^ (tile_reg[0] & U32_MASK)
                    ^ (tile_reg[tlen - 1] & U32_MASK)
                )
        elif opcode == MT_OP_SYLVESTER_FWHT:
            if (width & (width - 1)) != 0:
                return {
                    "contains_float": False,
                    "status": MT_STATUS_ERR_NOT_POW2,
                    "width": width,
                    "tile_count": tiles,
                    "stages_executed": s_idx,
                    "output_vec": [],
                }
            length = 1
            while length < width:
                step = length << 1
                for i in range(0, width, step):
                    for j in range(length):
                        u = vec[i + j]
                        v = vec[i + j + length]
                        vec[i + j] = _q16_add_sat(u, v)
                        vec[i + j + length] = _q16_add_sat(u, -v)
                length <<= 1
            if param0 > 0:
                sh = min(param0, 30)
                for i in range(width):
                    vec[i] = _to_i32(vec[i] >> sh)
            lineage = _fmix64(lineage ^ 0xF007F007 ^ width ^ (vec[0] & U32_MASK))
        elif opcode == MT_OP_TILE_CARRY_CONV:
            carry_prev = vec[width - 1]
            alpha = param0
            beta = param1
            for t in range(tiles):
                base = t * MT_TILE_WIDTH
                tlen = min(MT_TILE_WIDTH, width - base)
                prev_val = carry_prev
                next_carry = vec[base + tlen - 1]
                tile_reg = [0] * tlen
                for s in range(tlen):
                    cur = vec[base + s]
                    p0 = _q16_mul_tie_even(alpha, cur)
                    p1 = _q16_mul_tie_even(beta, prev_val)
                    tile_reg[s] = _q16_add_sat(p0, p1)
                    prev_val = cur
                vec[base : base + tlen] = tile_reg
                carry_prev = next_carry
                lineage = _fmix64(lineage ^ (t << 16) ^ (carry_prev & U32_MASK))
        elif opcode == MT_OP_TERNARY_MIX:
            cross_carry = param1
            for t in range(tiles):
                base = t * MT_TILE_WIDTH
                tlen = min(MT_TILE_WIDTH, width - base)
                tile_reg = [0] * tlen
                for s in range(tlen):
                    h = _fmix64(((seed & U32_MASK) << 32) ^ (t << 8) ^ s)
                    acc = cross_carry
                    for k in range(4):
                        code = (h >> (k * 2)) & 3
                        src_s = (s + k) % tlen
                        xv = vec[base + src_s]
                        if code == 1:
                            acc += xv
                        elif code == 3:
                            acc -= xv
                    if param0 > 0:
                        acc >>= min(param0, 16)
                    tile_reg[s] = _q16_add_sat(acc, 0)
                vec[base : base + tlen] = tile_reg
                cross_carry = tile_reg[tlen - 1] >> 4
                lineage = _fmix64(lineage ^ 0x7E124A11 ^ (tile_reg[0] & U32_MASK))
        elif opcode == MT_OP_FEISTEL_2I_SEAL:
            for t in range(tiles):
                base = t * MT_TILE_WIDTH
                tlen = min(MT_TILE_WIDTH, width - base)
                tile_fold = (seed ^ ((t * 0x9E3779B9) & U32_MASK) ^ (param0 & U32_MASK)) & U32_MASK
                for s in range(tlen):
                    tile_fold ^= (
                        (vec[base + s] & U32_MASK)
                        + 0x9E3779B9
                        + ((tile_fold << 6) & U32_MASK)
                        + (tile_fold >> 2)
                    ) & U32_MASK
                    tile_fold &= U32_MASK
                fL, fR = _feistel_fwd(fL, fR, tile_fold)
                lineage = _fmix64(lineage ^ (fL << 8) ^ fR ^ tile_fold)
        else:
            return {
                "contains_float": False,
                "status": MT_STATUS_ERR_BAD_OPCODE,
                "width": width,
                "tile_count": tiles,
                "stages_executed": s_idx,
                "output_vec": [],
            }

    energy_out = sum(v * v for v in vec) & U64_MASK
    lineage = _fmix64(lineage ^ energy_in ^ energy_out ^ (fL << 8) ^ fR)

    h = hashlib.sha256()
    h.update(b"vdna.multitile.v4\x00")
    h.update(struct.pack("<IIIBB", width, tiles, num_stages, fL, fR))
    for v in vec:
        h.update(struct.pack("<i", v))
    output_sha256 = h.hexdigest()

    return {
        "contains_float": False,
        "status": MT_STATUS_OK,
        "width": width,
        "tile_count": tiles,
        "stages_executed": num_stages,
        "rs_stream_bytes": expected_blocks * MT_RS_N,
        "rs_blocks_total": expected_blocks,
        "rs_blocks_with_errors": blocks_with_errors,
        "rs_bytes_healed": bytes_healed,
        "rs_unhealable_blocks": unhealable_blocks,
        "feistel_L": fL,
        "feistel_R": fR,
        "energy_in_folded": vdna_audit.fold_u64(energy_in),
        "energy_out_folded": vdna_audit.fold_u64(energy_out),
        "lineage_folded": vdna_audit.fold_u64(lineage),
        "output_sha256": output_sha256,
        "output_vec": vec,
    }


def execute_multitile_wasm_node(
    spec: Mapping[str, Any],
    *,
    wasm_path: pathlib.Path | None = None,
) -> dict[str, Any]:
    if shutil.which("node") is None:
        raise RuntimeError("node runtime not found on PATH")
    runner = _STAGE4_DIR / "vdna_multitile_runner.mjs"
    wp = wasm_path or (_STAGE4_DIR / "vdna_multitile_v4.wasm")
    proc = subprocess.run(
        ["node", str(runner), "exec", str(wp)],
        input=vdna_audit.canonical_json(dict(spec)),
        capture_output=True,
        text=True,
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(f"WASM multi-tile runner failed ({proc.returncode}): {proc.stderr}")
    raw = proc.stdout.strip()
    if vdna_audit.raw_json_has_float_token(raw):
        raise ValueError("MALFORMED_FLOAT_RECEIPT_EXCEPTION in WASM runner output")
    return json.loads(raw)


def seal_vdna_receipt(body: Mapping[str, Any]) -> dict[str, Any]:
    """Seal a strictly zero-float `vdna.receipt.v1` passing BOTH `vdna_audit.py` and `vdna_audit.mjs`."""
    core = dict(body)
    core["schema"] = "vdna.receipt.v1"
    core["contains_float"] = False
    core.pop("receipt_digest", None)
    raw_core = vdna_audit.canonical_json(core)
    if vdna_audit.raw_json_has_float_token(raw_core):
        raise ValueError("Refusing to seal receipt containing float token")
    if vdna_audit.json_has_unsafe_js_int(core):
        raise ValueError("Refusing to seal receipt containing unsafe JS int > 2^53-1")
    digest = hashlib.sha256(b"vdna.receipt.v1\x00" + raw_core.encode("ascii")).hexdigest()
    core["receipt_digest"] = digest
    return core


def dual_audit_receipt(receipt: Mapping[str, Any]) -> dict[str, Any]:
    """Audit a sealed receipt with BOTH Python `vdna_audit.py` and Node `vdna_audit.mjs`."""
    raw = vdna_audit.canonical_json(dict(receipt))
    py_no_float = not vdna_audit.raw_json_has_float_token(raw)
    py_js_safe = not vdna_audit.json_has_unsafe_js_int(receipt)
    schema = str(receipt.get("schema", ""))
    expected = str(receipt.get("receipt_digest", ""))
    core = {k: v for k, v in receipt.items() if k != "receipt_digest"}
    actual = hashlib.sha256(
        schema.encode("ascii") + b"\x00" + vdna_audit.canonical_json(core).encode("ascii")
    ).hexdigest()
    py_ok = py_no_float and py_js_safe and (receipt.get("contains_float") is False) and (actual == expected)

    node_ok = False
    node_reason = "NODE_UNAVAILABLE"
    if shutil.which("node") is not None:
        runner = _STAGE4_DIR / "vdna_multitile_runner.mjs"
        proc = subprocess.run(
            ["node", str(runner), "audit-receipt"],
            input=raw,
            capture_output=True,
            text=True,
            check=False,
        )
        if proc.returncode == 0:
            nres = json.loads(proc.stdout.strip())
            node_ok = bool(nres.get("ok"))
            node_reason = str(nres.get("reason", ""))
        else:
            node_reason = proc.stderr.strip() or f"EXIT_{proc.returncode}"

    return {
        "contains_float": False,
        "python_audit_pass": py_ok,
        "node_audit_pass": node_ok,
        "node_reason": node_reason,
        "dual_audit_pass": bool(py_ok and node_ok),
        "receipt_digest": expected,
    }


def run_multitile_wasm_transform(payload: Mapping[str, Any]) -> dict[str, Any]:
    """`vl.capability-envelope.v1` entrypoint for `vdna.multitile-wasm-transform`.

    Executes an arbitrarily wide (>32 slots) zero-float multi-tile layer across BOTH
    pure-Python reference and the 0-import WASM runtime (`vdna_multitile_v4.wasm`),
    injects RS(32,28) byte faults (verifying bit-exact healing up to 2 bytes/block and
    fail-closed rejection at 3 bytes/block), and audits the sealed receipt with both
    Python and Node auditors.
    """
    width = int(payload["width"])
    stages = list(payload["stages"])
    input_vec = [int(v) for v in payload["input_vec"]]
    init_L = int(payload.get("init_L", 11)) % 120
    init_R = int(payload.get("init_R", 29)) % 120
    faults = list(payload.get("faults", []))
    verify_unhealable = bool(payload.get("verify_unhealable_3byte_fault", True))

    raw_packet = pack_raw_multitile_packet(width, stages, input_vec, init_L=init_L, init_R=init_R)
    rs_clean = rs32_28_encode_stream(raw_packet)
    rs_faulted = inject_rs_faults(rs_clean, faults)

    py_clean = execute_multitile_rs_stream_python(rs_clean, len(raw_packet))
    py_healed = execute_multitile_rs_stream_python(rs_faulted, len(raw_packet))

    wasm_clean = execute_multitile_wasm_node(
        {"rs_stream_hex": rs_clean.hex(), "raw_len": len(raw_packet)}
    )
    wasm_healed = execute_multitile_wasm_node(
        {"rs_stream_hex": rs_faulted.hex(), "raw_len": len(raw_packet)}
    )

    bit_exact_py_wasm = (
        py_clean["status"] == MT_STATUS_OK
        and wasm_clean["status"] == MT_STATUS_OK
        and py_clean["output_sha256"] == wasm_clean["output_sha256"]
        and py_clean["output_vec"] == wasm_clean["output_vec"]
        and py_clean["feistel_L"] == wasm_clean["feistel_L"]
        and py_clean["feistel_R"] == wasm_clean["feistel_R"]
    )
    bit_exact_fault_healing = (
        py_healed["status"] == MT_STATUS_OK
        and wasm_healed["status"] == MT_STATUS_OK
        and wasm_healed["output_sha256"] == wasm_clean["output_sha256"]
        and py_healed["output_sha256"] == py_clean["output_sha256"]
        and wasm_healed["rs_bytes_healed"] == py_healed["rs_bytes_healed"]
    )

    unhealable_3byte_refused = True
    if verify_unhealable:
        rs_3err = inject_rs_faults(
            rs_clean,
            [
                {"block": 0, "offset": 1, "xor": 0xA5},
                {"block": 0, "offset": 10, "xor": 0x5A},
                {"block": 0, "offset": 27, "xor": 0x3C},
            ],
        )
        py_3err = execute_multitile_rs_stream_python(rs_3err, len(raw_packet))
        wasm_3err = execute_multitile_wasm_node(
            {"rs_stream_hex": rs_3err.hex(), "raw_len": len(raw_packet)}
        )
        unhealable_3byte_refused = (
            py_3err["status"] == MT_STATUS_ERR_UNHEALABLE_ECC
            and wasm_3err["status"] == MT_STATUS_ERR_UNHEALABLE_ECC
            and wasm_3err["rs_unhealable_blocks"] >= 1
        )

    receipt = seal_vdna_receipt(
        {
            "width": width,
            "tile_count": wasm_healed["tile_count"],
            "stages_executed": wasm_healed["stages_executed"],
            "wasm_bytes": wasm_healed["wasm_bytes"],
            "wasm_import_count": wasm_healed["wasm_import_count"],
            "rs_blocks_total": wasm_healed["rs_blocks_total"],
            "rs_bytes_healed": wasm_healed["rs_bytes_healed"],
            "feistel_L": wasm_healed["feistel_L"],
            "feistel_R": wasm_healed["feistel_R"],
            "energy_in_folded": wasm_healed["energy_in_folded"],
            "energy_out_folded": wasm_healed["energy_out_folded"],
            "lineage_folded": wasm_healed["lineage_folded"],
            "output_sha256": wasm_healed["output_sha256"],
            "bit_exact_py_wasm": bit_exact_py_wasm,
            "bit_exact_fault_healing": bit_exact_fault_healing,
            "unhealable_3byte_refused": unhealable_3byte_refused,
        }
    )
    audit = dual_audit_receipt(receipt)

    return {
        "contains_float": False,
        "status": "verified"
        if (bit_exact_py_wasm and bit_exact_fault_healing and unhealable_3byte_refused and audit["dual_audit_pass"])
        else "refused",
        "width": width,
        "tile_count": wasm_healed["tile_count"],
        "stages_executed": wasm_healed["stages_executed"],
        "wasm_bytes": wasm_healed["wasm_bytes"],
        "wasm_import_count": wasm_healed["wasm_import_count"],
        "rs_blocks_total": wasm_healed["rs_blocks_total"],
        "rs_bytes_healed": wasm_healed["rs_bytes_healed"],
        "feistel_L": wasm_healed["feistel_L"],
        "feistel_R": wasm_healed["feistel_R"],
        "energy_in_folded": wasm_healed["energy_in_folded"],
        "energy_out_folded": wasm_healed["energy_out_folded"],
        "output_sha256": wasm_healed["output_sha256"],
        "bit_exact_py_wasm": bit_exact_py_wasm,
        "bit_exact_fault_healing": bit_exact_fault_healing,
        "unhealable_3byte_refused": unhealable_3byte_refused,
        "dual_audit_pass": audit["dual_audit_pass"],
        "receipt_digest": receipt["receipt_digest"],
        "output_vec": wasm_healed["output_vec"],
    }


def _cli() -> int:
    raw = sys.stdin.read()
    payload = json.loads(raw)
    result = run_multitile_wasm_transform(payload)
    sys.stdout.write(vdna_audit.canonical_json(result) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(_cli())
