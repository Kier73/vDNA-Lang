# vDNA-Lang

**Hardware-Agnostic, Zero-Float, DNA-Inspired Executable Intermediate Representation (Genome IR) & Multi-Substrate Ribosome Runtime.**

vDNA-Lang decouples immutable algebraic programs (**Genotype / Genome IR**) from concrete execution hosts (**Phenotype / Host Ribosomes**), delivering bit-identical deterministic execution across bare-metal C11, zero-import WebAssembly (`17,881 B`), integer-only WebGPU (`WGSL`), zero-multiplier Verilog-2001 Moore RTL, Python, and Lean 4 formal proofs.

---

## Governing Mathematical Shape & Core Invariants

### 1. Quaternary Alphabet & $\mathrm{GF}(2^8)$ Quad-Codon Bijection (`SYN-01`, `SYN-03`)
Every 8-bit quad-codon byte $c \in [0x00, 0x\text{FF}]$ packs four 2-bit bases $b_i \in \{A=00, C=01, G=10, T=11\}$ MSB-first and maps 1-to-1 to $\mathrm{GF}(2^8) \cong \mathbb{F}_2[x]/(x^8 + x^4 + x^3 + x + 1)$ (`0x11B`):

$$c = (b_3 \ll 6) \mid (b_2 \ll 4) \mid (b_1 \ll 2) \mid b_0, \qquad \operatorname{comp}(c) = c \oplus \texttt{0xFF}, \qquad \operatorname{comp}(\operatorname{comp}(c)) = c$$

Executable instructions reside strictly inside explicit reading-frame delimiters `ORF_START` (`0x03` / `AAAT`) $\dots$ `ORF_STOP` (`0x0C` / `AATA`); intergenic/intronic spans carry proofs or metadata with zero effect on evaluation. Dynamic gene regulation lives in an external 2-bit epigenetic methylation overlay (`ACTIVE`, `SILENCED`, `ATTENUATED`, `AUDIT_TRACE`) leaving the immutable SHA-256 strand digest unchanged.

### 2. Three Inherited Universal SAVCE Laws
1. **Zero-Float Purity (`contains_float == False`):** Exact integers, `*_ppm`, reduced rationals, and saturating ties-to-even Q16.16 arithmetic (SAVCE T-14):
   $$a \otimes_{16} b = \operatorname{sat}_{32}\!\left(\operatorname{round\_half\_even}\!\left(\frac{a \cdot b}{2^{16}}\right)\right)$$
   Zero IEEE-754 floating-point instructions, zero `libm`, and raw-token JSON float rejection (defeating JS `Number.isInteger(0.0)`).
2. **Fitted $\neq$ Certified Authority Separation:** Receiver-local membrane policy overrides strand header intent flags; all execution budgets are pre-metered in integer ATP bounded by `ResourceVector`.
3. **Refusal Honesty & Self-Healing ECC:** Equator-straddling $S^3$ states ($|q.w| \le \varepsilon \ggg 1$), sheaf obstructions ($H^1(X,\mathcal{F}) \neq 0$), and ATP exhaustion trap fail-closed (`REFUSE_ABSTAIN`, `APOPTOSIS_HALT`). Physical frames heal up to 2 arbitrary byte faults per 32-byte block via systematic $\mathrm{RS}(32,28)$ over $\mathrm{GF}(2^8)$ ($d_{\min}=5$).

### 3. Tri-Modal Composable Execution (`EVL-01`)
- **Profile A (Minimal Sequential Transcription):** Structured stack machine in zero-import `wasm32` (`17,881 B`) and C11; unbounded loops/jumps forbidden.
- **Profile B (Reversible $2I$-Feistel):** Bijective state evolution over the 120-element binary icosahedral group $2I \subset \mathrm{Sp}(1)$ (`14.4 KiB` L1 Cayley table) with zero-residual rollback and ADE Molien spectral check $P(t) = (1 + t^{30})/((1-t^{12})(1-t^{20}))$:
  $$(L_{k+1}, R_{k+1}) = \bigl(R_k,\; L_k \cdot F_k(R_k, \text{event\_bits})\bigr)$$
- **Profile C (Parallel CRN Dataflow):** Church-Rosser confluent motif reactions $\{M_\alpha, M_\beta\} \xrightarrow{\text{Gene}_k} \{M_\gamma, M_\delta\}$ with deterministic counter PRNG `SHA256_CTR_64(seed, compartment_id, tick, lane_id)` and integer-only WGSL `(lo_u32, hi_u32)` 64-bit limbs.

---

## Verified Scorecard & Honest Boundaries

| Dimension | Status | Measured Evidence & Boundaries |
| :--- | :--- | :--- |
| **Zero-Float Dual Auditors** | **PROVED & VERIFIED (Local)** | `vdna_stage4/vdna_audit.py` passes Stage 4 (`590033bf...407`), AI Bootstrap (`e8028537...d37`), and Stage 1 (`02daddfe...bb9`) receipts; `vdna_stage4/vdna_audit.mjs` enforces T-06 raw-token float rejection in Node.js. |
| **Zero-Import WASM $\leftrightarrow$ Python Parity** | **PROVED & VERIFIED (Local)** | `vdna_stage4/vdna_vm_v3.wasm` (`17,881 B`, **0 imports**) instantiates cleanly in Node.js and matches `reference/stage1/vdna_ref.py` bit-for-bit on `two_i_mul`, `two_i_inv`, `gf256_mul`, `q16_mul_tie_even`, `v5_val`, and `chi5_char`. |
| **Stage 4 8-Core C11 Swarm (Linux Certified)** | **EMPIRICALLY CERTIFIED (Linux ELF)** | `vdna_swarm_v4` (`83,360 B`, `libc.so.6` only, `0` FP/SSE/AVX ops): `24.66M genomes/s` chaos campaign, `798.8M MACs/s` Q16.16/Ternary SWAR, live 5-process `AF_UNIX` $K_5$ Byzantine quorum (`3,012 us`, Classes 0–4). *Boundary:* POSIX `AF_UNIX` & `-mno-sse` GCC build targets Linux/CI (not native Windows MSVC). |
| **Moore FSM Silicon & WGSL** | **STATICALLY & TRACE VERIFIED** | `vdna_moore_fsm_rtl.v` (7 minimal states, `0` multipliers, `0` latches, 5/5 traces) and `vdna_crn_dataflow.wgsl` (`0` float tokens). |
| **Lean 4 Proof Spine** | **STATICALLY AUDITED** | 6 modules (`CodonBijection`, `ATPTermination`, `Feistel2IUncomputation`, `MembraneSheafIsolation`, `K5BianchiIdentity`, `UltrametricRouting`), 20 theorems, `0 sorry`, `0 axiom`, `0 Float`. *Boundary:* Local host check is static; full `lake build` requires a Lean 4 toolchain (see CI / `VL-Math`). |

---

## Repository Layout

```text
vDNA-Lang/
├── README.md                                          # This overview & governing equations
├── LICENSE                                            # MIT License (2026 Kier73)
├── MANIFEST.json                                      # Canonical zero-float SHA-256 repo manifest
├── .github/workflows/ci.yml                           # Automated Python, Node/WASM & Linux C11 zero-FP CI
├── 00_vDNA_Charter_and_Invariant_Registry.md          # Stage 0 Charter & 25 locked invariants (SYN/NSB/TYP/EVL/EFF)
├── 01_Codon_ISA_and_Framing_Spec.md                   # 256-codon ISA, 64B header, 12B ORF, epigenetic overlay
├── 02_Ribosome_Contract_and_Execution_Model.md        # RealizerSpec, tri-modal profiles, cross-target lowering
├── 03_Verification_and_Conformance_Plan.md            # L0–L4 conformance matrix & binary purity rules
├── 04_Stage1_Build_and_Certification_Report.md        # Stage 1 certified report (v0.1)
├── 05_Stage2_VirtualLayer_CRN_WASM_RTL_Report.md      # Stage 2 CRN/WASM/RTL report (v0.2)
├── 06_Stage3_WASM_VM_K5_Sheaf_Lean4_Report.md         # Stage 3 WASM VM / K5 sheaf / Lean 4 report (v0.3)
├── 07_Stage4_Autonomous_Swarm_RTL_Lean4_Final_Cert.md # Stage 4 final AI-to-AI swarm certification (v0.4)
├── vdna_stage4/                                       # Surfaced Stage 4 certified runtime, WASM, WGSL, RTL, Lean4 & auditors
├── reference/stage1/                                  # Surfaced Stage 1 pure-Python reference & 16 golden strands (.vdna/.vdnat)
├── tests/test_vdna_conformance.py                     # Zero-dependency Python + Node/WASM conformance test suite
└── vdna_stage{1..4}_certified_v0.{1..4}.zip           # Immutable signed stage certification archives (Drive-pinned)
```

---

## Quickstart & Local Verification

```bash
# 1. Run the zero-dependency Python + Node.js/WASM conformance & parity suite
python -m unittest discover -s tests -v

# 2. Independently audit the Stage 4 zero-float certification receipt & AI bootstrap manifest
python vdna_stage4/vdna_audit.py vdna_stage4/stage4_certification_receipt.json
python vdna_stage4/vdna_audit.py vdna_stage4/VDNA_AI_BOOTSTRAP.json

# 3. (Linux / WSL2 with GCC) Compile strictly zero-float C11 Stage 4 Swarm
gcc -std=gnu11 -O3 -Wall -Wextra -Werror -mno-sse -mno-sse2 -mno-mmx -mno-80387 \
    -pthread vdna_stage4/vdna_swarm_v4.c -o vdna_stage4/vdna_swarm_v4
./vdna_stage4/vdna_swarm_v4 --verify-ai-ops
./vdna_stage4/vdna_swarm_v4 --quorum-live
```

---

## Virtual Layer Ecosystem Links

- [**The-Virtual-Layer**](https://github.com/Kier73/The-Virtual-Layer) — Flagship multi-language Virtual Layer platform (`vl`, Rust `vl-core`, `vl-wasm`, 25-schema auditors)
- [**VLD-Genomic-Algebra**](https://github.com/Kier73/VLD-Genomic-Algebra) — GenomicTensor (`.gtn`) neural algebra & real EmbeddingGemma-2 zero-float translation/inference
- [**S.A.V.C.E**](https://github.com/Kier73/S.A.V.C.E) — Substrate Agnostic Virtual Computation Explorations (Theorems T-01..T-31, Stages 1–40, PIX-001..014)
- [**I_Star**](https://github.com/Kier73/I_Star) — Non-Abelian $I^* = 2I$ Sub-OS, Barrington policy compiler, and KR-HQM algebraic compiler

---

## License

MIT License — Copyright (c) 2026 Kier73. See [LICENSE](LICENSE).
