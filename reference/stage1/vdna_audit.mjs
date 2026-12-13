// vDNA-Lang Stage 1 Zero-Import Browser & Node ES Module Codec + Dual Auditor (v0.1)
// Enforces SAVCE T-06 Raw-Token JSON Float-Guard (defeating Number.isInteger(0.0)).

const BASES = "ACGT";
const CHAR_TO_BITS = { A: 0, C: 1, G: 2, T: 3 };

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
