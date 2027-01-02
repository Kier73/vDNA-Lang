# vDNA-Lang

vDNA-Lang defines a zero-float quaternary executable intermediate representation (Genome IR) and multi-substrate runtimes across Python, zero-import WebAssembly, C11, Verilog-2001 RTL, WGSL, and Lean 4. It encodes programs in 8-bit $\mathrm{GF}(2^8)$ quad-codon strands with explicit reading frames (`ORF_START` to `ORF_STOP`) and executes them under pre-metered integer ATP budgets, outputting bit-identical state digests and zero-float receipts.

Part of the Virtual Layer (VL-E) stack. Sits between `SAVCE` (inherited zero-float laws; capability root) and `temp-main`, `Intelligent-Emulation-main`, `Virtual Layer Observer`, and `The Virtual Layer` (downstream).

## Quick Start

Requires Python >=3.10 and Node.js >=18 (for zero-import WASM and ES module parity). Run from the repository root:

```sh
python -m unittest discover -s tests -v
python vdna_stage4/vdna_audit.py vdna_stage4/stage4_certification_receipt.json
python vdna_stage4/vdna_audit.py vdna_stage4/VDNA_AI_BOOTSTRAP.json
```

Observed results on cold local runs:

- `python -m unittest discover -s tests -v`: `Ran 15 tests ... OK` (covers Python/WASM parity, raw-token float rejection, 53-bit JS integer folding, multi-tile RS(32,28) healing, Sylvester FWHT energy conservation, static Lean 4 audit, capability manifest, and `MANIFEST.json`).
- `vdna_audit.py`: `PASS: vdna.stage4.certification.v1 zero-float verified`.

Optional Linux/WSL2 C11 Stage 4 swarm build (`-mno-sse -mno-sse2 -mno-mmx -mno-80387`):

```sh
gcc -std=gnu11 -O3 -Wall -Wextra -Werror -mno-sse -mno-sse2 -mno-mmx -mno-80387 \
  -pthread vdna_stage4/vdna_swarm_v4.c -o vdna_stage4/vdna_swarm_v4
./vdna_stage4/vdna_swarm_v4 --verify-ai-ops
./vdna_stage4/vdna_swarm_v4 --quorum-live
```

## Contracts and Invariants

- **Determinism:** Quad-codon encoding, Watson-Crick involution, Q16.16 rounding, RS(32,28) decoding, 2I-Feistel rounds, and `SHA256_CTR_64` CRN lanes execute bit-identically across Python, Node/WASM, and Linux C11.
- **Numeric policy:** Strict zero-float purity (`contains_float == False`). Arithmetic uses exact integers, `*_ppm`, saturating ties-to-even Q16.16 (`q16_mul_tie_even`), and folded 53-bit JSON integers; raw-token JSON scanners (`vdna_audit.py`, `vdna_audit.mjs`) reject float literals such as `0.0` and `1e3`.
- **Failure mode:** ATP exhaustion, $S^3$ equator ambiguity, sheaf $H^1$ obstructions, and 3+ byte block corruptions fail closed (`REFUSE_ABSTAIN`, `APOPTOSIS_HALT`, or `None` decode). Receiver membrane policy overrides strand header intent flags.
- **Data boundary:** Local cross-platform tests verify Python, zero-import `vdna_vm_v3.wasm` (`17,881 B`, 0 imports), and static Lean 4 purity. Full Linux C11 swarm benchmarks require GCC on Linux/WSL2, and full Lean kernel compilation requires Lean 4.36.0.

## Codebase Map

- `reference/stage1/`: Pure-Python reference (`vdna_ref.py`), Stage 1 auditor, and 16 golden `.vdna`/`.vdnat` strands.
- `vdna_stage4/`: Certified Stage 4 runtime (`vdna_swarm_v4.c`, `vdna_vm_v3.wasm`), dual auditors (`vdna_audit.py`, `vdna_audit.mjs`), Moore RTL (`vdna_moore_fsm_rtl.v`), WGSL (`vdna_crn_dataflow.wgsl`), and 7 Lean 4 proof modules (`vdna_stage4/lean4/VDNA/`).
- `tests/`: Zero-dependency conformance and multi-tile WASM parity suites (`test_vdna_conformance.py`, `test_vdna_multitile_wasm.py`).
- `capabilities/`: 15-key manifest (`vdna.multitile-wasm-transform.capability.json`).
- `00_*.md` through `07_*.md`: Charter, Codon ISA, Ribosome contract, and Stage 1–4 certification reports.
- `MANIFEST.json`: Zero-float SHA-256 repository manifest.

## Component Status

| Component | Status | Verification |
|---|---|---|
| Python Reference, Dual Auditors & Zero-Import WASM (`17,881 B`) | Verified locally | `python -m unittest discover -s tests -v` (15 tests OK) |
| Multi-Tile WASM Transform Capability | Verified locally | `capabilities/vdna.multitile-wasm-transform.capability.json` + `tests/test_vdna_multitile_wasm.py` |
| Stage 4 C11 8-Core Swarm (`vdna_swarm_v4.c`) | Certified (Linux ELF) | GCC `-mno-sse` build on Linux/WSL2; C11 zero-float check runs locally |
| Moore FSM Verilog RTL & Integer WGSL | Static / trace verified | `vdna_stage4/vdna_moore_fsm_rtl.v`, `vdna_stage4/vdna_crn_dataflow.wgsl` |
| Lean 4 Proof Spine (7 modules incl. `Q16LoweringSoundness.lean`) | Statically audited locally | `0 sorry`, `0 axiom`, `0 Float` verified in `test_vdna_conformance.py` |

## Documentation

- Mathematical equations and tri-modal execution profiles: [docs/THEORY.md](docs/THEORY.md)
- Measured certification scorecard and stage reports: [docs/STATUS.md](docs/STATUS.md)
- Primary specifications: [00_vDNA_Charter_and_Invariant_Registry.md](00_vDNA_Charter_and_Invariant_Registry.md), [01_Codon_ISA_and_Framing_Spec.md](01_Codon_ISA_and_Framing_Spec.md), [02_Ribosome_Contract_and_Execution_Model.md](02_Ribosome_Contract_and_Execution_Model.md), [03_Verification_and_Conformance_Plan.md](03_Verification_and_Conformance_Plan.md)
