#!/usr/bin/env python3
"""Conformance, cross-substrate parity, and RS(32,28) fault-healing tests for vDNA-Lang Multi-Tile 0-Import WASM."""
from __future__ import annotations

import hashlib
import json
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
STAGE4 = ROOT / "vdna_stage4"

if str(STAGE4) not in sys.path:
    sys.path.insert(0, str(STAGE4))

import vdna_audit
import vdna_multitile_runner as mr


class TestVDNAMultiTileWasm(unittest.TestCase):
    def test_c11_source_zero_float_purity(self):
        for name in ("vdna_multitile_v4.h", "vdna_multitile_v4.c", "vdna_multitile_cli.c"):
            txt = (STAGE4 / name).read_text(encoding="utf-8")
            code = re.sub(r"/\*.*?\*/", "", txt, flags=re.DOTALL)
            code = re.sub(r"//[^\n]*", "", code)
            self.assertNotRegex(code, r"\b(float|double)\b", msg=f"FP type found in {name}")
            self.assertNotIn("<math.h>", code, msg=f"math.h found in {name}")

    def test_wasm_binary_zero_imports_strict(self):
        if shutil.which("node") is None:
            self.skipTest("node not on PATH")
        wasm_path = STAGE4 / "vdna_multitile_v4.wasm"
        self.assertTrue(wasm_path.is_file())
        js = (
            "const fs=require('fs');"
            "const b=fs.readFileSync(process.argv[1]);"
            "WebAssembly.compile(b).then(m=>{"
            "const imps=WebAssembly.Module.imports(m);"
            "const exps=WebAssembly.Module.exports(m).map(e=>e.name);"
            "console.log(JSON.stringify({bytes:b.length,imports:imps.length,exports:exps}));"
            "});"
        )
        res = subprocess.run(["node", "-e", js, str(wasm_path)], capture_output=True, text=True, check=True)
        info = json.loads(res.stdout.strip())
        self.assertEqual(info["imports"], 0)
        self.assertGreater(info["bytes"], 1000)
        self.assertIn("vdna_mt_exec_rs_buf", info["exports"])

    def test_multitile_widths_above_32_slots_parity_and_rs_healing(self):
        if shutil.which("node") is None:
            self.skipTest("node not on PATH")
        for width in (64, 128, 256, 512):
            with self.subTest(width=width):
                stages = [
                    {"opcode": mr.MT_OP_Q16_AFFINE, "param0": 0x00014000, "param1": 1024, "seed": 42 + width},
                    {"opcode": mr.MT_OP_TILE_CARRY_CONV, "param0": 0x0000C000, "param1": 0x00004000, "seed": 7},
                    {"opcode": mr.MT_OP_SYLVESTER_FWHT, "param0": 4, "param1": 0, "seed": 13},
                    {"opcode": mr.MT_OP_TERNARY_MIX, "param0": 1, "param1": 19, "seed": 99},
                    {"opcode": mr.MT_OP_FEISTEL_2I_SEAL, "param0": 31337, "param1": 0, "seed": 55},
                ]
                inp = [((i * 197 - 6400) * 13) for i in range(width)]
                # Inject 2-byte errors in multiple distinct RS(32,28) blocks (header, stage desc, & tile payload)
                raw = mr.pack_raw_multitile_packet(width, stages, inp)
                n_blocks = (len(raw) + mr.MT_RS_K - 1) // mr.MT_RS_K
                faults = [
                    {"block": 0, "offset": 2, "xor": 0xA5},
                    {"block": 0, "offset": 29, "xor": 0x5A},
                    {"block": n_blocks // 2, "offset": 0, "xor": 0xFF},
                    {"block": n_blocks // 2, "offset": 31, "xor": 0x11},
                    {"block": n_blocks - 1, "offset": 14, "xor": 0x77},
                ]
                out = mr.run_multitile_wasm_transform(
                    {
                        "width": width,
                        "stages": stages,
                        "input_vec": inp,
                        "faults": faults,
                        "verify_unhealable_3byte_fault": True,
                    }
                )
                self.assertEqual(out["status"], "verified")
                self.assertIs(out["contains_float"], False)
                self.assertEqual(out["width"], width)
                self.assertEqual(out["tile_count"], width // 32)
                self.assertGreater(out["tile_count"], 1)
                self.assertEqual(out["wasm_import_count"], 0)
                self.assertEqual(out["rs_bytes_healed"], 5)
                self.assertTrue(out["bit_exact_py_wasm"])
                self.assertTrue(out["bit_exact_fault_healing"])
                self.assertTrue(out["unhealable_3byte_refused"])
                self.assertTrue(out["dual_audit_pass"])
                self.assertEqual(len(out["output_sha256"]), 64)
                self.assertEqual(len(out["output_vec"]), width)

    def test_sylvester_fwht_exact_parseval_energy_conservation_wide_layer(self):
        if shutil.which("node") is None:
            self.skipTest("node not on PATH")
        width = 256  # 8 tiles of 32 slots
        inp = [((i * 11 - 1280) // 3) for i in range(width)]
        stages = [{"opcode": mr.MT_OP_SYLVESTER_FWHT, "param0": 0, "param1": 0, "seed": 1}]
        out = mr.run_multitile_wasm_transform(
            {
                "width": width,
                "stages": stages,
                "input_vec": inp,
                "faults": [
                    {"block": 1, "offset": 5, "xor": 0xAA},
                    {"block": 1, "offset": 21, "xor": 0x55},
                ],
                "verify_unhealable_3byte_fault": True,
            }
        )
        self.assertEqual(out["status"], "verified")
        e_in = vdna_audit.unfold_u64(out["energy_in_folded"])
        e_out = vdna_audit.unfold_u64(out["energy_out_folded"])
        # Exact Parseval theorem: ||H_W x||_2^2 == W * ||x||_2^2 with 0 rounding loss!
        self.assertEqual(e_out, width * e_in)

    def test_rs32_28_healing_boundary_0_1_2_vs_3_4_bytes(self):
        if shutil.which("node") is None:
            self.skipTest("node not on PATH")
        width = 64
        stages = [{"opcode": mr.MT_OP_Q16_AFFINE, "param0": 0x00010000, "param1": 0, "seed": 1}]
        inp = [i * 100 for i in range(width)]
        raw = mr.pack_raw_multitile_packet(width, stages, inp)
        rs_clean = mr.rs32_28_encode_stream(raw)
        clean_res = mr.execute_multitile_wasm_node({"rs_stream_hex": rs_clean.hex(), "raw_len": len(raw)})
        self.assertEqual(clean_res["status"], mr.MT_STATUS_OK)

        # 0, 1, 2 byte corruptions in a single RS(32,28) block heal bit-exactly
        for n_err in (0, 1, 2):
            faults = [{"block": 2, "offset": 3 + k * 9, "xor": 0x33 + k * 17} for k in range(n_err)]
            rs_f = mr.inject_rs_faults(rs_clean, faults)
            wres = mr.execute_multitile_wasm_node({"rs_stream_hex": rs_f.hex(), "raw_len": len(raw)})
            pres = mr.execute_multitile_rs_stream_python(rs_f, len(raw))
            self.assertEqual(wres["status"], mr.MT_STATUS_OK)
            self.assertEqual(wres["rs_bytes_healed"], n_err)
            self.assertEqual(wres["output_sha256"], clean_res["output_sha256"])
            self.assertEqual(pres["output_sha256"], clean_res["output_sha256"])

        # 3 and 4 byte corruptions in one block MUST fail closed
        for n_err in (3, 4):
            faults = [{"block": 2, "offset": 2 + k * 7, "xor": 0xA1 + k * 13} for k in range(n_err)]
            rs_f = mr.inject_rs_faults(rs_clean, faults)
            wres = mr.execute_multitile_wasm_node({"rs_stream_hex": rs_f.hex(), "raw_len": len(raw)})
            pres = mr.execute_multitile_rs_stream_python(rs_f, len(raw))
            self.assertEqual(wres["status"], mr.MT_STATUS_ERR_UNHEALABLE_ECC)
            self.assertEqual(pres["status"], mr.MT_STATUS_ERR_UNHEALABLE_ECC)
            self.assertEqual(wres["rs_unhealable_blocks"], 1)

    def test_native_c11_x86_aarch64_riscv64_parity_if_wsl_available(self):
        if shutil.which("wsl") is None or shutil.which("node") is None:
            self.skipTest("wsl or node unavailable")
        width = 128
        stages = [
            {"opcode": mr.MT_OP_Q16_AFFINE, "param0": 0x00014000, "param1": 512, "seed": 17},
            {"opcode": mr.MT_OP_TILE_CARRY_CONV, "param0": 0x0000A000, "param1": 0x00006000, "seed": 23},
            {"opcode": mr.MT_OP_SYLVESTER_FWHT, "param0": 3, "param1": 0, "seed": 31},
            {"opcode": mr.MT_OP_FEISTEL_2I_SEAL, "param0": 9001, "param1": 0, "seed": 77},
        ]
        inp = [((i * 131 - 4096) * 7) for i in range(width)]
        raw = mr.pack_raw_multitile_packet(width, stages, inp)
        rs_clean = mr.rs32_28_encode_stream(raw)
        faults = [
            {"block": 0, "offset": 4, "xor": 0xA5},
            {"block": 0, "offset": 28, "xor": 0x5A},
            {"block": 5, "offset": 11, "xor": 0xCC},
        ]
        rs_faulted = mr.inject_rs_faults(rs_clean, faults)
        py_res = mr.execute_multitile_rs_stream_python(rs_faulted, len(raw))
        wasm_res = mr.execute_multitile_wasm_node({"rs_stream_hex": rs_faulted.hex(), "raw_len": len(raw)})
        self.assertEqual(py_res["output_sha256"], wasm_res["output_sha256"])

        wsl_stage4 = "/mnt/c/Users/kross/Downloads/VL-E/vDNA-Lang/vdna_stage4"
        build_cmd = (
            f"cd {wsl_stage4} && "
            "gcc -O2 -std=c11 -Wall -Wextra -Werror -fno-tree-vectorize -fno-tree-slp-vectorize "
            "-mno-sse -mno-sse2 -mno-mmx -mno-avx -msoft-float vdna_multitile_v4.c vdna_multitile_cli.c -o /tmp/vdna_mt_x86_64 && "
            "aarch64-linux-gnu-gcc -O2 -std=c11 -Wall -Wextra -Werror -mgeneral-regs-only -static "
            "vdna_multitile_v4.c vdna_multitile_cli.c -o /tmp/vdna_mt_aarch64 && "
            "riscv64-linux-gnu-gcc -O2 -std=c11 -Wall -Wextra -Werror -static "
            "vdna_multitile_v4.c vdna_multitile_cli.c -o /tmp/vdna_mt_riscv64"
        )
        subprocess.run(["wsl", "bash", "-lc", build_cmd], check=True, capture_output=True)
        blob = struct.pack("<II", len(raw), len(rs_faulted)) + rs_faulted
        for cmd in (
            "/tmp/vdna_mt_x86_64",
            "qemu-aarch64 /tmp/vdna_mt_aarch64",
            "qemu-riscv64 /tmp/vdna_mt_riscv64",
        ):
            proc = subprocess.run(["wsl", "bash", "-lc", cmd], input=blob, capture_output=True, check=True)
            txt = proc.stdout.decode("utf-8").strip()
            self.assertFalse(vdna_audit.raw_json_has_float_token(txt))
            out = json.loads(txt)
            self.assertEqual(out["status"], 0)
            self.assertEqual(out["output_sha256"], wasm_res["output_sha256"])
            self.assertEqual(out["rs_bytes_healed"], 3)
            self.assertEqual(out["feistel_L"], wasm_res["feistel_L"])
            self.assertEqual(out["feistel_R"], wasm_res["feistel_R"])

    def test_capability_manifest_valid_15_keys(self):
        cap_path = ROOT / "capabilities" / "vdna.multitile-wasm-transform.capability.json"
        self.assertTrue(cap_path.is_file())
        raw = cap_path.read_text(encoding="utf-8")
        self.assertFalse(vdna_audit.raw_json_has_float_token(raw))
        env = json.loads(raw)
        self.assertEqual(len(env.keys()), 15)
        self.assertEqual(env["schema"], "vl.capability-envelope.v1")
        for art in env["executable_artifacts"]:
            fp = ROOT / art["path"]
            self.assertTrue(fp.is_file(), msg=f"missing artifact {art['path']}")
            self.assertEqual(hashlib.sha256(fp.read_bytes()).hexdigest(), art["sha256"])


if __name__ == "__main__":
    unittest.main()
