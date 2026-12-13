#!/usr/bin/env python3
"""Zero-dependency conformance & cross-substrate parity tests for vDNA-Lang."""
import hashlib
import json
import pathlib
import re
import shutil
import subprocess
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
STAGE4 = ROOT / "vdna_stage4"
STAGE1 = ROOT / "reference" / "stage1"

sys.path.insert(0, str(STAGE1))
import vdna_ref  # noqa: E402


class TestVDNALangConformance(unittest.TestCase):
    def test_stage_receipts_zero_float_auditor(self):
        targets = [
            (STAGE4 / "vdna_audit.py", STAGE4 / "stage4_certification_receipt.json"),
            (STAGE4 / "vdna_audit.py", STAGE4 / "VDNA_AI_BOOTSTRAP.json"),
            (STAGE1 / "vdna_audit.py", STAGE1 / "stage1_certification_receipt.json"),
        ]
        for auditor, receipt in targets:
            res = subprocess.run(
                [sys.executable, str(auditor), str(receipt)],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(res.returncode, 0, msg=f"{receipt.name}: {res.stdout} {res.stderr}")
            self.assertIn("PASS:", res.stdout)

    def test_codon_bijection_and_watson_crick_involution(self):
        all_bytes = bytes(range(256))
        txt = vdna_ref.encode_vdnat(all_bytes)
        self.assertEqual(vdna_ref.decode_vdnat(txt), all_bytes)
        self.assertEqual(vdna_ref.comp_bytes(vdna_ref.comp_bytes(all_bytes)), all_bytes)
        self.assertEqual(vdna_ref.revcomp_bytes(vdna_ref.revcomp_bytes(all_bytes)), all_bytes)

    def test_golden_strands_binary_text_bijection(self):
        golden_dir = STAGE1 / "golden_strands"
        vdna_files = sorted(golden_dir.glob("*.vdna"))
        self.assertGreaterEqual(len(vdna_files), 16)
        for vf in vdna_files:
            tf = vf.with_suffix(".vdnat")
            self.assertTrue(tf.exists(), msg=f"Missing {tf.name}")
            raw = vf.read_bytes()
            decoded = vdna_ref.decode_vdnat(tf.read_text(encoding="utf-8"))
            self.assertEqual(decoded, raw, msg=f"Bijection mismatch on {vf.name}")

    def test_q16_ties_to_even_and_rs32_28_and_2i_feistel(self):
        # T-14 ties-to-even checks
        self.assertEqual(vdna_ref.q16_mul_tie_even(0x00018000, 0x00010000), 0x00018000)
        # 1.5 * 0.5 = 0.75; test exact half-LSB tie (rem == 0x8000)
        self.assertEqual(vdna_ref.q16_mul_tie_even(3, 0x00008000), 2)
        self.assertEqual(vdna_ref.q16_mul_tie_even(1, 0x00008000), 0)

        # RS(32,28) heals up to 2 arbitrary byte corruptions and fails closed on 3-byte corruption
        msg = bytes((i * 7 + 3) & 0xFF for i in range(28))
        cw = bytearray(vdna_ref.rs32_28_encode_block(msg))
        self.assertEqual(len(cw), 32)
        cw[4] ^= 0xA5
        cw[29] ^= 0x5A
        healed, errs = vdna_ref.rs32_28_decode_block(bytes(cw))
        self.assertEqual(errs, 2)
        self.assertEqual(healed, msg)
        cw[11] ^= 0xFF
        healed3, errs3 = vdna_ref.rs32_28_decode_block(bytes(cw))
        self.assertIsNone(healed3)
        self.assertEqual(errs3, -1)

        # Reversible 2I-Feistel roundtrip
        L0, R0 = 17, 89
        L1, R1 = vdna_ref.feistel_2i_round_fwd(L0, R0, 0x1357)
        Lr, Rr = vdna_ref.feistel_2i_round_rev(L1, R1, 0x1357)
        self.assertEqual((Lr, Rr), (L0, R0))

    def test_lean4_static_zero_sorry_zero_axiom_zero_float(self):
        lean_dir = STAGE4 / "lean4" / "VDNA"
        lean_files = sorted(lean_dir.glob("*.lean"))
        self.assertEqual(len(lean_files), 6)
        for lf in lean_files:
            txt = lf.read_text(encoding="utf-8")
            # Strip Lean block comments /- ... -/ and line comments -- ...
            code = re.sub(r"/-.*?-/", "", txt, flags=re.DOTALL)
            code = re.sub(r"--[^\n]*", "", code)
            self.assertNotRegex(code, r"\bsorry\b", msg=f"sorry found in {lf.name}")
            self.assertNotRegex(code, r"\baxiom\b", msg=f"axiom found in {lf.name}")
            self.assertNotRegex(code, r"\bFloat\b", msg=f"Float found in {lf.name}")

    def test_node_es_module_and_zero_import_wasm_parity(self):
        if shutil.which("node") is None:
            self.skipTest("node not on PATH")
        js_code = r"""
import fs from 'fs';
import { pathToFileURL } from 'url';
const root = process.argv[1];
const mod = await import(pathToFileURL(root + '/vdna_stage4/vdna_audit.mjs').href);

// 1. Raw-token T-06 float guard checks
if (!mod.rawJsonHasFloatToken('{"x":0.0}')) process.exit(11);
if (!mod.rawJsonHasFloatToken('{"x":1e3}')) process.exit(12);
if (mod.rawJsonHasFloatToken('{"x":0,"s":"0.0"}')) process.exit(13);

// 2. Bijection + Watson-Crick involution across all 256 bytes
const all = new Uint8Array(256);
for (let i = 0; i < 256; i++) all[i] = i;
const dec = mod.decodeVdnat(mod.encodeVdnat(all));
for (let i = 0; i < 256; i++) if (dec[i] !== all[i]) process.exit(14);
const comp2 = mod.compBytes(mod.compBytes(all));
for (let i = 0; i < 256; i++) if (comp2[i] !== all[i]) process.exit(15);

// 3. Zero-import WASM micro-VM instantiation & kernel checks
const wasmBytes = fs.readFileSync(root + '/vdna_stage4/vdna_vm_v3.wasm');
const wasmMod = await WebAssembly.compile(wasmBytes);
if (WebAssembly.Module.imports(wasmMod).length !== 0) process.exit(16);
const inst = await WebAssembly.instantiate(wasmMod, {});
const ex = inst.exports;
const out = {
  two_i_mul_89_91: ex.two_i_mul(89, 91),
  two_i_inv_89: ex.two_i_inv(89),
  gf256_mul_57_83: ex.gf256_mul(0x57, 0x83),
  q16_tie_3: ex.q16_mul_tie_even(3, 0x00008000),
  q16_tie_1: ex.q16_mul_tie_even(1, 0x00008000),
  v5_125: ex.v5_val(125),
  chi5_7: ex.chi5_char(7),
};
console.log(JSON.stringify(out));
"""
        res = subprocess.run(
            ["node", "--input-type=module", "-e", js_code, str(ROOT)],
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertEqual(res.returncode, 0, msg=f"node failed: {res.stdout} {res.stderr}")
        out = json.loads(res.stdout.strip())
        self.assertEqual(out["two_i_mul_89_91"], vdna_ref.TWOI_CAYLEY[89][91])
        self.assertEqual(out["two_i_inv_89"], vdna_ref.TWOI_INV[89])
        self.assertEqual(out["gf256_mul_57_83"], vdna_ref.gf256_mul(0x57, 0x83))
        self.assertEqual(out["q16_tie_3"], vdna_ref.q16_mul_tie_even(3, 0x00008000))
        self.assertEqual(out["q16_tie_1"], vdna_ref.q16_mul_tie_even(1, 0x00008000))
        self.assertEqual(out["v5_125"], vdna_ref.v5_valuation(125))
        self.assertEqual(out["chi5_7"], vdna_ref.chi5_character(7))

    def test_manifest_sha256_and_zero_float(self):
        mf = ROOT / "MANIFEST.json"
        if not mf.exists():
            self.skipTest("MANIFEST.json not generated yet")
        raw = mf.read_text(encoding="utf-8")
        # Raw float-token check
        sys.path.insert(0, str(STAGE4))
        import vdna_audit  # noqa: E402
        self.assertFalse(vdna_audit.raw_json_has_float_token(raw))
        data = json.loads(raw)
        self.assertIs(data["contains_float"], False)
        for entry in data["files"]:
            fp = ROOT / entry["path"]
            self.assertTrue(fp.exists(), msg=f"Missing manifest file {entry['path']}")
            h = hashlib.sha256(fp.read_bytes()).hexdigest()
            self.assertEqual(h, entry["sha256"], msg=f"SHA-256 drift on {entry['path']}")
            self.assertEqual(fp.stat().st_size, entry["bytes"])


if __name__ == "__main__":
    unittest.main()
