// vDNA-Lang Stage 1 Zero-Import Browser & Node ES Module Codec + Dual Auditor (v0.1)
// Enforces SAVCE T-06 Raw-Token JSON Float-Guard (defeating Number.isInteger(0.0)).

const BASES = "ACGT";
const CHAR_TO_BITS = { A: 0, C: 1, G: 2, T: 3 };

export const JS_MAX_SAFE_INT = Number.MAX_SAFE_INTEGER; // 2^53 - 1
export const VDNA_NONE_SENTINEL_BIGINT = 0x7FFFFFFFFFFFFFFFn;
export const VDNA_NONE_SENTINEL_FOLDED = Object.freeze({ hi32: 0x7FFFFFFF, lo32: 0xFFFFFFFF });

export function foldU64(x) {
  const bx = typeof x === "bigint" ? x : BigInt(x);
  if (bx < 0n || bx > 0xFFFFFFFFFFFFFFFFn) {
    throw new RangeError(`foldU64 out of uint64 range: ${x}`);
  }
  return { hi32: Number((bx >> 32n) & 0xFFFFFFFFn), lo32: Number(bx & 0xFFFFFFFFn) };
}

export function unfoldU64(f) {
  const hi = f.hi32;
  const lo = f.lo32;
  if (!Number.isInteger(hi) || !Number.isInteger(lo) || hi < 0 || hi > 0xFFFFFFFF || lo < 0 || lo > 0xFFFFFFFF) {
    throw new RangeError("unfoldU64 expects uint32 hi32/lo32 limbs");
  }
  return (BigInt(hi) << 32n) | BigInt(lo);
}

export function foldI64(x) {
  const bx = typeof x === "bigint" ? x : BigInt(x);
  if (bx < -(1n << 63n) || bx > ((1n << 63n) - 1n)) {
    throw new RangeError(`foldI64 out of int64 range: ${x}`);
  }
  return foldU64(bx & 0xFFFFFFFFFFFFFFFFn);
}

export function unfoldI64(f) {
  const u = unfoldU64(f);
  return u >= (1n << 63n) ? u - (1n << 64n) : u;
}

export function isNoneSentinelFolded(f) {
  return !!f && f.hi32 === 0x7FFFFFFF && f.lo32 === 0xFFFFFFFF;
}

export function fold52U64(x) {
  const bx = typeof x === "bigint" ? x : BigInt(x);
  if (bx < 0n || bx > 0xFFFFFFFFFFFFFFFFn) {
    throw new RangeError(`fold52U64 out of uint64 range: ${x}`);
  }
  return Number((bx & 0x000FFFFFFFFFFFFFn) ^ (bx >> 52n));
}

export function jsonHasUnsafeJsInt(obj) {
  if (obj === null || typeof obj === "boolean" || typeof obj === "string") return false;
  if (typeof obj === "number") return !Number.isInteger(obj) || Math.abs(obj) > JS_MAX_SAFE_INT;
  if (Array.isArray(obj)) return obj.some(jsonHasUnsafeJsInt);
  if (typeof obj === "object") return Object.values(obj).some(jsonHasUnsafeJsInt);
  return false;
}

// Raw-token MAX_SAFE_INTEGER guard: catches >2^53-1 integers BEFORE JSON.parse loses precision.
export function rawJsonHasUnsafeJsIntToken(rawText) {
  let inStr = false;
  let esc = false;
  for (let i = 0; i < rawText.length; i++) {
    const ch = rawText[i];
    if (inStr) {
      if (esc) { esc = false; continue; }
      if (ch === "\\") { esc = true; continue; }
      if (ch === '"') inStr = false;
      continue;
    }
    if (ch === '"') { inStr = true; continue; }
    if (ch === "-" || (ch >= "0" && ch <= "9")) {
      let j = i;
      while (j < rawText.length && /[0-9eE.+\-]/.test(rawText[j])) j++;
      const tok = rawText.slice(i, j);
      if (tok.includes(".") || tok.includes("e") || tok.includes("E")) return true;
      const bv = BigInt(tok);
      if (bv > 9007199254740991n || bv < -9007199254740991n) return true;
      i = j - 1;
    }
  }
  return false;
}

export function encodeVdnat(bytes, groupPerLine = 16) {
  const codons = [];
  for (let i = 0; i < bytes.length; i++) {
    const b = bytes[i];
    codons.push(
      BASES[(b >> 6) & 3] +
      BASES[(b >> 4) & 3] +
      BASES[(b >> 2) & 3] +
      BASES[b & 3]
    );
  }
  if (groupPerLine <= 0) return codons.join("");
  const lines = [];
  for (let i = 0; i < codons.length; i += groupPerLine) {
    lines.push(codons.slice(i, i + groupPerLine).join(" "));
  }
  return lines.join("\n");
}

export function decodeVdnat(text, mutationTolerant = false) {
  const bases = [];
  for (const rawLine of text.split(/\r?\n/)) {
    const semi = rawLine.indexOf(";");
    const line = semi >= 0 ? rawLine.slice(0, semi) : rawLine;
    for (const ch of line) {
      if (ch === " " || ch === "\t") continue;
      const v = CHAR_TO_BITS[ch];
      if (v === undefined) {
        if (mutationTolerant) continue;
        throw new Error(`INVALID_ALPHABET_FAULT: ${ch}`);
      }
      bases.push(v);
    }
  }
  if (bases.length % 4 !== 0) {
    if (mutationTolerant) {
      while (bases.length % 4 !== 0) bases.push(0);
    } else {
      throw new Error("FRAME_ALIGNMENT_FAULT");
    }
  }
  const out = new Uint8Array(bases.length / 4);
  for (let i = 0; i < out.length; i++) {
    out[i] = (bases[i*4] << 6) | (bases[i*4+1] << 4) | (bases[i*4+2] << 2) | bases[i*4+3];
  }
  return out;
}

export function compBytes(bytes) {
  const out = new Uint8Array(bytes.length);
  for (let i = 0; i < bytes.length; i++) out[i] = bytes[i] ^ 0xFF;
  return out;
}

// Strict Raw-Token JSON Float-Guard (T-06): rejects 0.0, 1.5, 1e3 outside strings!
export function rawJsonHasFloatToken(rawText) {
  let inStr = false;
  let esc = false;
  for (let i = 0; i < rawText.length; i++) {
    const ch = rawText[i];
    if (inStr) {
      if (esc) { esc = false; continue; }
      if (ch === "\\") { esc = true; continue; }
      if (ch === '"') inStr = false;
      continue;
    }
    if (ch === '"') { inStr = true; continue; }
    if (ch === "-" || (ch >= "0" && ch <= "9")) {
      let j = i;
      while (j < rawText.length && /[0-9eE.+\-]/.test(rawText[j])) j++;
      const tok = rawText.slice(i, j);
      if (tok.includes(".") || tok.includes("e") || tok.includes("E")) {
        return true;
      }
      i = j - 1;
    }
  }
  return false;
}

export function canonicalJson(obj) {
  if (obj === null || typeof obj !== "object") return JSON.stringify(obj);
  if (Array.isArray(obj)) return "[" + obj.map(canonicalJson).join(",") + "]";
  const keys = Object.keys(obj).sort();
  return "{" + keys.map(k => JSON.stringify(k) + ":" + canonicalJson(obj[k])).join(",") + "}";
}

export async function verifyReceiptRaw(rawJsonText) {
  if (rawJsonHasFloatToken(rawJsonText)) {
    return { ok: false, reason: "MALFORMED_FLOAT_RECEIPT_EXCEPTION" };
  }
  const obj = JSON.parse(rawJsonText);
  if (obj.contains_float !== false || obj.schema !== "vdna.receipt.v1") {
    return { ok: false, reason: "SCHEMA_OR_FLOAT_FLAG_VIOLATION" };
  }
  const expected = obj.receipt_digest;
  const copy = { ...obj };
  delete copy.receipt_digest;
  const msg = new TextEncoder().encode("vdna.receipt.v1\0" + canonicalJson(copy));
  const subtle = globalThis.crypto?.subtle;
  if (!subtle) return { ok: true, reason: "STRUCTURAL_OK_NO_SUBTLE" };
  const digestBuf = await subtle.digest("SHA-256", msg);
  const actual = Array.from(new Uint8Array(digestBuf)).map(b => b.toString(16).padStart(2, "0")).join("");
  return actual === expected ? { ok: true, reason: "EXACT_MATCH" } : { ok: false, reason: "DIGEST_MISMATCH" };
}
