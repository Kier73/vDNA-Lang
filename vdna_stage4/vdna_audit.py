#!/usr/bin/env python3
"""Independent zero-import vDNA-Lang receipt, zero-float raw-token auditor & JS-safe integer folder."""
import hashlib, json, sys

JS_MAX_SAFE_INT = (1 << 53) - 1
FOLD52_MASK = (1 << 52) - 1
U32_MASK = 0xFFFFFFFF
U64_MASK = 0xFFFFFFFFFFFFFFFF
VDNA_NONE_SENTINEL = 0x7FFFFFFFFFFFFFFF
VDNA_NONE_SENTINEL_FOLDED = {"hi32": 0x7FFFFFFF, "lo32": 0xFFFFFFFF}

def fold_u64(x: int) -> dict:
    if isinstance(x, bool) or not isinstance(x, int) or x < 0 or x > U64_MASK:
        raise ValueError(f"fold_u64 expects uint64 int, got {x!r}")
    return {"hi32": (x >> 32) & U32_MASK, "lo32": x & U32_MASK}

def unfold_u64(f: dict) -> int:
    hi = f["hi32"]
    lo = f["lo32"]
    if isinstance(hi, bool) or isinstance(lo, bool) or not isinstance(hi, int) or not isinstance(lo, int):
        raise ValueError("unfold_u64 expects integer hi32/lo32 limbs")
    if not (0 <= hi <= U32_MASK and 0 <= lo <= U32_MASK):
        raise ValueError("unfold_u64 limb out of u32 range")
    return (hi << 32) | lo

def fold_i64(x: int) -> dict:
    if isinstance(x, bool) or not isinstance(x, int) or x < -(1 << 63) or x > (1 << 63) - 1:
        raise ValueError(f"fold_i64 expects int64 int, got {x!r}")
    return fold_u64(x & U64_MASK)

def unfold_i64(f: dict) -> int:
    u = unfold_u64(f)
    return u - (1 << 64) if u >= (1 << 63) else u

def is_none_sentinel_folded(f: dict) -> bool:
    return isinstance(f, dict) and f.get("hi32") == 0x7FFFFFFF and f.get("lo32") == 0xFFFFFFFF

def fold52_u64(x: int) -> int:
    if isinstance(x, bool) or not isinstance(x, int) or x < 0 or x > U64_MASK:
        raise ValueError(f"fold52_u64 expects uint64 int, got {x!r}")
    return (x & FOLD52_MASK) ^ (x >> 52)

def json_has_unsafe_js_int(obj) -> bool:
    if isinstance(obj, bool) or obj is None or isinstance(obj, str):
        return False
    if isinstance(obj, float):
        return True
    if isinstance(obj, int):
        return abs(obj) > JS_MAX_SAFE_INT
    if isinstance(obj, list):
        return any(json_has_unsafe_js_int(v) for v in obj)
    if isinstance(obj, dict):
        return any(json_has_unsafe_js_int(v) for v in obj.values())
    return False

_FOLD_U64_KEYS = ("etag_u64", "f2_syndrome", "lineage_digest64", "atp_used", "ecc_healed")
_FOLD_I64_KEYS = ("stack_top",)

def fold_wire_record(record: dict) -> dict:
    out = {}
    for k, v in record.items():
        if k in _FOLD_U64_KEYS and isinstance(v, int) and not isinstance(v, bool):
            out[k + "_folded"] = fold_u64(v)
        elif k in _FOLD_I64_KEYS and isinstance(v, int) and not isinstance(v, bool):
            out[k + "_folded"] = fold_i64(v)
        else:
            out[k] = v
    return out

def unfold_wire_record(record: dict) -> dict:
    out = {}
    for k, v in record.items():
        if k.endswith("_folded") and isinstance(v, dict):
            base = k[:-7]
            if base in _FOLD_U64_KEYS:
                out[base] = unfold_u64(v)
                continue
            if base in _FOLD_I64_KEYS:
                out[base] = unfold_i64(v)
                continue
        out[k] = v
    return out

def raw_json_has_float_token(raw_text: str) -> bool:
    in_str = esc = False
    i, n = 0, len(raw_text)
    while i < n:
        ch = raw_text[i]
        if in_str:
            if esc: esc = False
            elif ch == "\\": esc = True
            elif ch == '"': in_str = False
            i += 1
            continue
        if ch == '"': in_str = True; i += 1; continue
        if ch == "-" or ("0" <= ch <= "9"):
            j = i
            while j < n and raw_text[j] in "0123456789eE.+-": j += 1
            tok = raw_text[i:j]
            if "." in tok or "e" in tok or "E" in tok: return True
            i = j; continue
        i += 1
    return False

def canonical_json(obj) -> str:
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True)

def audit_file(path: str) -> int:
    raw = open(path, "r", encoding="utf-8").read()
    if raw_json_has_float_token(raw):
        print("FAIL: MALFORMED_FLOAT_RECEIPT_EXCEPTION")
        return 1
    obj = json.loads(raw)
    if obj.get("contains_float") is not False:
        print("FAIL: contains_float is not false")
        return 1
    schema = obj.get("schema", "")
    key = "sealed_certification_sha256" if schema in ("vdna.stage1.certification.v1", "vdna.stage2.certification.v1", "vdna.stage3.certification.v1", "vdna.stage4.certification.v1", "vdna.ai.bootstrap.v4") else "receipt_digest"
    expected = obj.get(key)
    core = {k: v for k, v in obj.items() if k != key}
    actual = hashlib.sha256(schema.encode("ascii") + b"\x00" + canonical_json(core).encode("ascii")).hexdigest()
    if actual != expected:
        print(f"FAIL: digest mismatch {actual} != {expected}")
        return 1
    print(f"PASS: {schema} zero-float verified ({actual})")
    return 0

if __name__ == "__main__":
    sys.exit(audit_file(sys.argv[1]))
