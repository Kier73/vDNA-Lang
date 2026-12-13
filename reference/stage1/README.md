# vDNA-Lang — Stage 1 Certified Bundle (v0.1)

Verdict: `VDNA_STAGE1_CERTIFIED_PASS`
Sealed Certification SHA-256: `02daddfeeb6154449a53d58f6f98b15a3a07dfe5888868c8eabefe5ddc6dbbb9`

## Included Artifacts
- `vdna_ribosome.c` & `vdna_2i_tables.h`: Zero-float, zero-libm C11 reference ribosome (`-std=c11 -O2 -Wall -Wextra -Werror -mno-sse -mno-sse2 -mno-mmx -mno-80387`, 46120 B ELF, 0 FP ops, 0 `mov*p[sd]`, `libc.so.6` only).
- `vdna_ref.py`: Zero-dependency Python 3 reference ribosome, `.vdna` <-> `.vdnat` codec, `2I` exact `(1/2)Z[phi]` table generator, and `RS(32,28)` codec.
- `vdna_wgsl_limbs.wgsl`: Canonical zero-float WebGPU WGSL `(lo_u32, hi_u32)` limb & Q16.16 ties-to-even compute kernel (0 float tokens).
- `vdna_audit.py` & `vdna_audit.mjs`: Independent zero-import Python & Browser/Node ES module auditors with raw-token JSON float-literal guard (SAVCE T-06).
- `golden_strands/`: 18 paired `.vdna` / `.vdnat` golden test genomes achieving 18/18 bit-identical cross-language parity.
- `stage1_certification_receipt.json`: Cryptographically sealed zero-float certification receipt.

## Quick Build & Audit
```bash
gcc -std=c11 -O2 -Wall -Wextra -Werror -mno-sse -mno-sse2 -mno-mmx -mno-80387 vdna_stage1/vdna_ribosome.c -o vdna_ribosome
python3 vdna_stage1/vdna_audit.py vdna_stage1/stage1_certification_receipt.json
./vdna_ribosome --fuzz 50000
```
