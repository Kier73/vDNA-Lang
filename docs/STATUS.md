# vDNA-Lang — Verified Scorecard and Stage History

This document preserves the component certification scorecard and stage history moved out of `README.md`.

## Verified Scorecard and Boundaries

| Dimension | Status | Measured Evidence and Scope Boundaries |
|---|---|---|
| **Zero-Float Dual Auditors** | Verified locally (`tests/test_vdna_conformance.py`) | `vdna_stage4/vdna_audit.py` passes Stage 4 (`590033bf...407`), AI Bootstrap (`e8028537...d37`), and Stage 1 (`02daddfe...bb9`) receipts. `vdna_stage4/vdna_audit.mjs` enforces SAVCE T-06 raw-token float rejection and safe 53-bit integer folding in Node.js. |
| **Zero-Import WASM and Python Parity** | Verified locally (`tests/test_vdna_conformance.py`) | `vdna_stage4/vdna_vm_v3.wasm` (`17,881 B`, 0 imports) instantiates in Node.js and matches `reference/stage1/vdna_ref.py` bit-for-bit on `two_i_mul`, `two_i_inv`, `gf256_mul`, `q16_mul_tie_even`, `v5_val`, and `chi5_char`. |
| **Stage 4 8-Core C11 Swarm (Linux ELF)** | Empirically certified on Linux (receipt-archived) | `vdna_swarm_v4` (`83,360 B`, `libc.so.6` only, 0 FP/SSE/AVX ops): `24.66M genomes/s` chaos campaign, `798.8M MACs/s` Q16.16/Ternary SWAR, live 5-process `AF_UNIX` $K_5$ Byzantine quorum (`3,012 us`, Classes 0–4). Boundary: POSIX `AF_UNIX` and `-mno-sse` GCC flags target Linux/CI, not Windows MSVC. |
| **Moore FSM Silicon and WGSL** | Statically and trace verified | `vdna_stage4/vdna_moore_fsm_rtl.v` (7 minimal states, 0 multipliers, 0 latches, 5/5 traces) and `vdna_stage4/vdna_crn_dataflow.wgsl` (0 float tokens). |
| **Lean 4 Proof Spine** | Statically audited locally | 7 Lean modules in `vdna_stage4/lean4/VDNA/` (`CodonBijection`, `ATPTermination`, `Feistel2IUncomputation`, `MembraneSheafIsolation`, `K5BianchiIdentity`, `UltrametricRouting`, `Q16LoweringSoundness`), 0 `sorry`, 0 `axiom`, 0 `Float`. Boundary: local conformance check is static; full `lake build` requires a Lean 4.36.0 toolchain. |

## Stage Reports

- [../03_Verification_and_Conformance_Plan.md](../03_Verification_and_Conformance_Plan.md)
- [../04_Stage1_Build_and_Certification_Report.md](../04_Stage1_Build_and_Certification_Report.md)
- [../05_Stage2_VirtualLayer_CRN_WASM_RTL_Report.md](../05_Stage2_VirtualLayer_CRN_WASM_RTL_Report.md)
- [../06_Stage3_WASM_VM_K5_Sheaf_Lean4_Report.md](../06_Stage3_WASM_VM_K5_Sheaf_Lean4_Report.md)
- [../07_Stage4_Autonomous_Swarm_RTL_Lean4_Final_Cert.md](../07_Stage4_Autonomous_Swarm_RTL_Lean4_Final_Cert.md)
