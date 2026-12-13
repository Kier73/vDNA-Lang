#!/usr/bin/env python3
"""Independent zero-import vDNA-Lang receipt & zero-float raw-token auditor."""
import hashlib, json, sys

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
