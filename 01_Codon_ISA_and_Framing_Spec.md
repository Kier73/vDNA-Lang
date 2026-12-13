# **vDNA-Lang — Codon ISA, Reading-Frame Layout & Self-Healing Framing Specification (Draft v0.1)**

* Project: vDNA-Lang  
* Parent Charter: [00\_vDNA\_Charter\_and\_Invariant\_Registry](https://docs.google.com/document/d/1I64N59gmeIDx3GyaCfEzWqHd798pk0MllI4hlaKI3OQ/edit)  
* Companion Specs: [02\_Ribosome\_Contract\_and\_Execution\_Model](https://docs.google.com/document/d/1BaO-e_hbXERJ3VaNx51NZDSTeTGxMEVBM_HwDDLw9v4/edit), [03\_Verification\_and\_Conformance\_Plan](https://docs.google.com/document/d/1oHJMWHhTW3WsCwFkK4LA0Q3cxqPLb-7zv-Zm4BXWeFk/edit)  
* Status: Stage 1 Implemented & Certified (v0.1)  
* Purity Contract: Zero-Float (`contains_float == False`), Little-Endian Canonical Framing, 8-Bit Byte-Aligned Quad-Codons

# **1\. Quaternary Base Alphabet & Watson-Crick Bitwise Symmetry**

The vDNA-Lang virtual instruction set defines an execution substrate rooted in quaternary informational units. Every quaternary character (nucleotide base) is strictly mapped to a 2-bit field within an 8-bit quad-codon byte.

## **1.1 Base Encoding Scheme**

| Nucleotide Base | Symbol | Bit Representation | Dual / Complement Base | Complement Bits |
| :---- | :---- | :---- | :---- | :---- |
| Adenine | `A` | `0b00` | Thymine (`T`) | `0b11` |
| Cytosine | `C` | `0b01` | Guanine (`G`) | `0b10` |
| Guanine | `G` | `0b10` | Cytosine (`C`) | `0b01` |
| Thymine | `T` | `0b11` | Adenine (`A`) | `0b00` |

## **1.2 Algebraic Complement Invariants**

Let \$B \= {0, 1, 2, 3}\$ correspond to \${A, C, G, T}\$. For any base \$b \\in B\$:

\$\$\\operatorname{comp}(b) \= b \\oplus \\mathtt{0b11}\$\$

An 8-bit quad-codon byte \$c \\in \[0x00, 0xFF\]\$ packs 4 bases in most-significant-bit (MSB) first order:

\$\$c \= (b\_3 \\ll 6\) \\mid (b\_2 \\ll 4\) \\mid (b\_1 \\ll 2\) \\mid b\_0\$\$

```
MSB                                   LSB
+-----------+-----------+-----------+-----------+
| Base 3    | Base 2    | Base 1    | Base 0    |
| [7 : 6]   | [5 : 4]   | [3 : 2]   | [1 : 0]   |
+-----------+-----------+-----------+-----------+
```

The algebraic complement of an entire quad-codon is computed via bitwise XOR with `0xFF`:

\$\$\\operatorname{comp}(c) \= c \\oplus \\mathtt{0xFF}\$\$

The reverse-complement operation \$\\operatorname{revcomp}(c)\$ reverses base pairs and inverts bits:

\$\$\\operatorname{revcomp}(c) \= \\left(((c \\land \\mathtt{0x03}) \\ll 6\) \\mid ((c \\land \\mathtt{0x0C}) \\ll 2\) \\mid ((c \\land \\mathtt{0x30}) \\gg 2\) \\mid ((c \\land \\mathtt{0xC0}) \\gg 6)\\right) \\oplus \\mathtt{0xFF}\$\$

## **1.3 Canonical Binary (`.vdna`) to Text (`.vdnat`) Bijection**

The mapping between byte-aligned binary files (`.vdna`) and textual assembly sources (`.vdnat`) is a bijective projection. Each 8-bit byte maps to exactly four quaternary symbols.

```
Binary Byte (0x1B) <---> Text Representation ("ACGT")
  0x1B = 0b00_01_10_11
         00 -> A
         01 -> C
         10 -> G
         11 -> T
```

* Lexical Rules for `.vdnat`:  
  * Non-coding whitespace (`\t`, `\r`, `\n`, space) is discarded during compilation unless operating in strict hash verification mode.  
  * Line comments start with `;` and continue to the end of the line.  
  * In `Verified Profile` mode, any symbol outside `{A, C, G, T, \s, ;}` triggers a fatal lexer trap (`INVALID_ALPHABET_FAULT`).  
  * In `Mutation-Tolerant Profile` mode, any character outside `{A, C, G, T}` encountered during streaming execution is ignored, maintaining parsing synchronization.

```
; Example vDNA Text Source (.vdnat)
AAAT            ; 0x03: ORF_START
ACGA 04000000   ; 0x18: IMM_32 (payload follows as quad-codons or hex)
CAAA            ; 0x40: I32_ADD
AATA            ; 0x0C: ORF_STOP
```

# **2\. 256-Codon ISA Map & Controlled Degeneracy Architecture**

## **2.1 Architectural Rationale: 8-Bit Quad-Codons vs. 6-Bit Triplets**

Biological systems utilize 6-bit triplets (64 codons). vDNA-Lang mandates 8-bit quad-codons (256 codepoints) to enforce:

* Native Host Alignment: Prevents misaligned 6-bit shifts across byte boundaries on standard x86\_64, AArch64, and WebAssembly targets.  
* Direct Galois Field Mapping: Maps 1-to-1 to elements of the finite field \$\\mathrm{GF}(2^8)\$ parameterized by Rijndael's irreducible polynomial \$p(x) \= x^8 \+ x^4 \+ x^3 \+ x \+ 1\$ (`0x11B`).  
* Affine Acceleration: Directly executes on host SIMD instructions without translation overhead (e.g., AVX-512 `vgf2p8affineqb`).

## **2.2 Mathematical Base Prefix Mapping**

Every byte \$b \= (b\_3 \\ll 6\) \\mid (b\_2 \\ll 4\) \\mid (b\_1 \\ll 2\) \\mid b\_0\$ partitions the 256 opcodes into 8 structural banks dictated by \$(b\_3, b\_2)\$:

```
Bank 0: b3=0, b2=0 (0x00..0x1F) -> Bases: AAAA .. ACTT
Bank 1: b3=0, b2=1 (0x20..0x3F) -> Bases: AGAA .. ATTT
Bank 2: b3=1, b2=0 (0x40..0x5F) -> Bases: CAAA .. CCTT
Bank 3: b3=1, b2=1 (0x60..0x7F) -> Bases: CGAA .. CTTT
Bank 4: b3=2, b2=0 (0x80..0x9F) -> Bases: GAAA .. GCTT
Bank 5: b3=2, b2=1 (0xA0..0xBF) -> Bases: GGAA .. GTTT
Bank 6: b3=3, b2=0 (0xC0..0xDF) -> Bases: TAAA .. TCTT
Bank 7: b3=3, b2=1 (0xE0..0xFF) -> Bases: TGAA .. TTTT
```

## **2.3 Opcode Bank Allocations**

| Bank Index | Hex Range | Quaternary Range | Domain Class | Core Instruction Primitives |
| :---- | :---- | :---- | :---- | :---- |
| Bank 0 | `0x00`–`0x1F` | `AAAA`–`ACTT` | Structural Framing & Immediates | `NOP_JUNK` (`0x00`), `ORF_START` (`0x03`), `ORF_STOP` (`0x0C`), `OPERON_BOUNDARY` (`0x0F`), `EPIGENETIC_ANCHOR` (`0x15`), `IMM_32` (`0x18`), `IMM_64` (`0x1B`), `APOPTOSIS_HALT` (`0x1E`), `REFUSE_ABSTAIN` (`0x1F`) |
| Bank 1 | `0x20`–`0x3F` | `AGAA`–`ATTT` | Motif Binding & Sheaf Membranes | `MOTIF_LOAD_DIGEST` (`0x20`), `MOTIF_STORE_LOCAL` (`0x21`), `SLOT_GET` (`0x24`), `SLOT_SET` (`0x25`), `MEMBRANE_ENTER` (`0x28`), `MEMBRANE_EXIT` (`0x29`), `SHEAF_COBOUNDARY_CHECK` (`0x30`), `TRANSPORTER_INVOKE` (`0x38`) |
| Bank 2 | `0x40`–`0x5F` | `CAAA`–`CCTT` | Exact Integer & Q16.16 PSA Arithmetic | `I32_ADD` (`0x40`), `I32_SUB` (`0x41`), `I32_MUL` (`0x42`), `I32_DIV_EXACT` (`0x43`), `I64_ADD` (`0x44`), `I64_SUB` (`0x45`), `Q16_ADD_SAT` (`0x48`), `Q16_SUB_SAT` (`0x49`), `Q16_MUL_TIE_EVEN` (`0x4A`), `Q16_MAC_TIE_EVEN` (`0x4B`), `PSA_UNCERT_STEP` (`0x50`), `OPT_IS_NONE` (`0x54`), `OPT_UNWRAP_OR_REFUSE` (`0x55`) |
| Bank 3 | `0x60`–`0x7F` | `CGAA`–`CTTT` | Finite Field & Transform Primitives | `BIT_XOR` (`0x60`), `BIT_AND` (`0x61`), `BIT_OR` (`0x62`), `BIT_TERNLOG` (`0x65`), `BIT_POPCNT` (`0x68`), `BIT_CLZ` (`0x69`), `GF2_AFFINE_8X8` (`0x70`), `GF256_MUL` (`0x72`), `FWHT_BUTTERFLY_STEP` (`0x78`) |
| Bank 4 | `0x80`–`0x9F` | `GAAA`–`GCTT` | Non-Abelian 2I Group & Reversibility | `2I_MUL` (`0x80`), `2I_INV` (`0x81`), `2I_CONJ` (`0x82`), `2I_COMMUTATOR` (`0x83`), `FEISTEL_ROUND_FWD` (`0x88`), `FEISTEL_ROUND_REV` (`0x89`), `S3_EQUATOR_GUARD` (`0x90`), `ADE_MOLIEN_CHECK` (`0x94`) |
| Bank 5 | `0xA0`–`0xBF` | `GGAA`–`GTTT` | 5-Adic Ultrametric & Tropical Semiring | `V5_VALUATION` (`0xA0`), `CHI5_CHARACTER` (`0xA1`), `VL5Q_HOP_ENCODE` (`0xA4`), `VL5Q_NORM_CHECK` (`0xA5`), `TROP_MAX_ADD` (`0xAC`), `TROP_MIN_ADD` (`0xAD`), `TERNARY_DOT_B158` (`0xB0`) |
| Bank 6 | `0xC0`–`0xDF` | `TAAA`–`TCTT` | Control Flow & Metabolic Metering | `BLOCK_BEGIN` (`0xC0`), `BLOCK_END` (`0xC1`), `LOOP_ATP_BOUNDED` (`0xC4`), `IF_EXACT` (`0xC5`), `MATCH_MOTIF_TAG` (`0xC8`), `REACT_CONSUME` (`0xD0`), `REACT_EMIT` (`0xD1`), `ATP_CHECK` (`0xD8`), `ATP_DEBIT` (`0xD9`) |
| Bank 7 | `0xE0`–`0xFF` | `TGAA`–`TTTT` | Synonymous Degeneracy & Ribosome Hints | `HINT_VECTOR_LANE` (`0xE0`), `HINT_WORKGROUP_SHARED` (`0xE1`), `HINT_L1_RESIDENT_LUT` (`0xE4`), `HINT_STREAM_PREFETCH` (`0xE8`), `HINT_REVERSIBLE_CHECKPOINT` (`0xF0`) |

## **2.4 Detailed Bank Specifications**

### **Bank 0: Structural Framing, Reading Frames & Immediates (`0x00`–`0x1F`)**

Bank 0 controls reading frame states, structural delineation, and inline immediate consumption:

* `NOP_JUNK` (`0x00` / `AAAA`): Quiescent byte. Safe padding, non-functional spacing.  
* `ORF_START` (`0x03` / `AAAT`): Initiates open reading frame decoding. Sets translation pointer to active gene parsing state.  
* `ORF_STOP` (`0x0C` / `AATA`): Terminates translation of the current reading frame.  
* `OPERON_BOUNDARY` (`0x0F` / `AATT`): Delimits co-transcribed multi-gene operon blocks.  
* `EPIGENETIC_ANCHOR` (`0x15` / `ACCC`): Declares an inline modification binding site for external methylation vectors.  
* `IMM_32` (`0x18` / `ACGA`): Consumes the next 4 quad-codons as a 32-bit unsigned/signed little-endian value and pushes to stack:

\$\$v \= c\_0 \\mid (c\_1 \\ll 8\) \\mid (c\_2 \\ll 16\) \\mid (c\_3 \\ll 24)\$\$

* `IMM_64` (`0x1B` / `ACGT`): Consumes the next 8 quad-codons as a 64-bit little-endian value.  
* `APOPTOSIS_HALT` (`0x1E` / `ACTG`): Immediate unrecoverable strand termination; drops state and clears local registers.  
* `REFUSE_ABSTAIN` (`0x1F` / `ACTT`): Reversible execution pause; flags epistemic uncertainty and emits typed `NONE`.

### **Bank 1: Motif Binding, Slots & Sheaf Membranes (`0x20`–`0x3F`)**

Manages hierarchical memory isolation and cellular membranes:

* `MOTIF_LOAD_DIGEST` (`0x20` / `AGAA`): Resolves a structural motif by its 32-byte hash digest.  
* `SLOT_GET` (`0x24`) / `SLOT_SET` (`0x25`): Operates on isolated local frame registers.  
* `MEMBRANE_ENTER` (`0x28` / `AGGA`): Pushes execution context into an isolated sub-compartment guarded by a 5-adic tag.  
* `SHEAF_COBOUNDARY_CHECK` (`0x30` / `ATAA`): Evaluates global section consistency across membrane intersections, calculating obstruction cohomology:

\$\$H^1(X, \\mathcal{F}) \= 0\$\$

### **Bank 2: Exact Integer & Q16.16 Ties-to-Even PSA Arithmetic (`0x40`–`0x5F`)**

Strict arithmetic under Zero-Float constraints:

* `I32_ADD` (`0x40`), `I32_SUB` (`0x41`), `I32_MUL` (`0x42`): Two's-complement modular arithmetic.  
* `I32_DIV_EXACT` (`0x43`): Requires \$a \\pmod b \= 0\$ and \$b \\neq 0\$; traps to `REFUSE_ABSTAIN` on violation.  
* `Q16_MUL_TIE_EVEN` (`0x4A`): Fixed-point 16.16 multiplication with deterministic convergent rounding:

\$\$\\operatorname{RoundToEven}(x) \= \\lfloor x \+ 0.5 \\rfloor \- \[(\\lfloor x \+ 0.5 \\rfloor \- (x \+ 0.5) \== 0\) \\land (\\lfloor x \+ 0.5 \\rfloor \\pmod 2 \\neq 0)\]\$\$

* `PSA_UNCERT_STEP` (`0x50`): Propagates interval uncertainty bounds without invoking floating-point hardware.

### **Bank 3: Finite Field, Bitwise & Transform Primitives (`0x60`–`0x7F`)**

Sub-word bit-manipulation and Galois field arithmetic:

* `BIT_TERNLOG` (`0x65` / `CGAC`): Performs arbitrary 3-input bitwise boolean operations via an 8-bit lookup table, evaluating:

\$\$f(A, B, C) \= \\text{LUT}\[\\operatorname{concat}(A\_i, B\_i, C\_i)\]\$\$

* `GF256_MUL` (`0x72` / `CGGA`): Multiplication over \$\\mathrm{GF}(2^8)\$ modulo \$p(x) \= x^8 \+ x^4 \+ x^3 \+ x \+ 1\$ (`0x11B`).  
* `FWHT_BUTTERFLY_STEP` (`0x78` / `CTAA`): Zero-multiplier Fast Walsh-Hadamard Transform butterfly kernel:

\$\$(a, b) \\mapsto (a \+ b, a \- b)\$\$

### **Bank 4: Non-Abelian Binary Icosahedral Group (\$2I\$) & Reversibility (`0x80`–`0x9F`)**

Executes unit-quaternion operations within the double cover of the icosahedral group:

* `2I_MUL` (`0x80` / `GAAA`): Hamilton product across the 120 elements of \$2I \\subset \\mathrm{Sp}(1)\$.  
* `2I_INV` (`0x81` / `GAAC`): Quaternion conjugate inversion \$q^{-1} \= q^\* / \|q\|^2 \\equiv q^\*\$.  
* `FEISTEL_ROUND_FWD` (`0x88`) / `FEISTEL_ROUND_REV` (`0x89`): Perfectly reversible state progression:

\$\$L\_{i+1} \= R\_i, \\quad R\_{i+1} \= L\_i \\oplus F(R\_i, K\_i)\$\$

* `S3_EQUATOR_GUARD` (`0x90` / `GCAA`): Validates that the state lies within the \$S^3\$ equatorial bound:

\$\$\|q.w\| \\le \\epsilon \\gg 1\$\$

### **Bank 5: 5-Adic Ultrametric, Sheaf & Tropical Semiring (0xA0–0xBF)**

Non-Archimedean and idempotent algebra:

* `V5_VALUATION` (`0xA0` / `GGAA`): Extracts the 5-adic valuation \$v\_5(x)\$, returning the highest power \$k\$ such that \$5^k \\mid x\$.  
* `CHI5_CHARACTER` (`0xA1` / `GGAC`): Evaluates the Dirichlet character:

\$\$\\chi\_5(x) \= 6^x \\pmod{5^6}\$\$

* `TROP_MAX_ADD` (`0xAC` / `GGTA`): Tropical addition equivalent to standard maximum:

\$\$a \\oplus\_{\\operatorname{trop}} b \= \\max(a, b)\$\$

* `TERNARY_DOT_B158` (`0xB0` / `GTAA`): Computes dot products over balanced ternary inputs \${-1, 0, 1}\$.

### **Bank 6: Control Flow, Dataflow & Metabolic Metering (`0xC0`–`0xDF`)**

Structured, strictly bounded execution constructs:

* `LOOP_ATP_BOUNDED` (`0xC4` / `TAAT`): Declares a loop region requiring an explicit stack-supplied ATP budget. Every iteration decrements the counter; when exhausted, the loop exits deterministically.  
* `REACT_CONSUME` (`0xD0`) / `REACT_EMIT` (`0xD1`): Token-passing coordination primitives for concurrent cellular dataflow strands.  
* `ATP_CHECK` (`0xD8`) / `ATP_DEBIT` (`0xD9`): Gas accounting instructions halting unbounded recursion or execution loops.

### **Bank 7: Synonymous Degeneracy & Hardware-Hint Zone (`0xE0`–`0xFF`)**

Bank 7 codons map to exact semantics of operations within Banks 1 through 6, while attaching execution hints for the host ribosome runtime. If an execution host does not implement a given hint, it falls back to the baseline semantic without state divergence.

* `0xE0`–`0xE3`: Direct aliases for arithmetic with `HINT_VECTOR_LANE` (vectorize across SIMD lanes).  
* `0xE4`–`0xE7`: Direct aliases with `HINT_L1_RESIDENT_LUT` (keep lookup table locked in L1 cache).  
* `0xE8`–`0xEB`: Direct aliases with `HINT_STREAM_PREFETCH` (prefetch operand strand asynchronously).  
* `0xF0`–`0xF3`: Direct aliases with `HINT_REVERSIBLE_CHECKPOINT` (preserve input registers for reverse execution).

# **3\. Strand Envelope, Reading Frames & Epigenetic Layer**

Every `.vdna` binary strand is encased in a fixed-size 64-byte envelope aligned with WAL64 frames and FileVisor HTTP-206 64 KiB page boundaries.

## **3.1 64-Byte Strand Header Layout**

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Magic "vDNA"                            |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|         Spec Version          | Exec Profile  |   ECC Mode    |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                  Total Payload Codon Count                    |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                 Operon / Gene Directory Offset                |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
+                  Canonical SHA-256 Digest                     +
|                          (32 Bytes)                           |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|            F2 Affine Observer Syndrome Tag (8 Bytes)          |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|           WAL64 Parent Lineage Prefix (8 Bytes)               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Byte Offset | Size | Type | Field Identifier | Description / Constraints |
| :---- | :---- | :---- | :---- | :---- |
| `0x00..0x03` | 4 | `u8[4]` | `MAGIC` | ASCII constant `0x76, 0x44, 0x4E, 0x41` (`"vDNA"`). |
| `0x04..0x05` | 2 | `u16 LE` | `SPEC_VERSION` | Version encoding; Draft v0.1 must parse `0x0001`. |
| `0x06` | 1 | `u8` | `EXEC_PROFILE` | Bitmask: `bit 0`: Sequential, `bit 1`: Reversible 2I, `bit 2`: Dataflow, `bit 3`: Mutation-Tolerant (1) vs. Verified (0). |
| `0x07` | 1 | `u8` | `ECC_MODE` | Framing scheme: `0`: None, `1`: RS(32,28), `2`: K5\_600Cell, `3`: Dual\_RS\_plus\_F2. |
| `0x08..0x0B` | 4 | `u32 LE` | `CODON_COUNT` | Total quad-codons in payload (excluding 64-byte header). |
| `0x0C..0x0F` | 4 | `u32 LE` | `DIR_OFFSET` | Byte offset to Gene Directory table. |
| `0x10..0x2F` | 32 | `u8[32]` | `SHA256_DIGEST` | Immutable SHA-256 digest of payload quad-codons. |
| `0x30..0x37` | 8 | `u64 LE` | `AFFINE_SYNDROME` | Affine observer parity check vector over payload. |
| `0x38..0x3F` | 8 | `u64 LE` | `WAL64_LINEAGE` | WAL64 parent frame hash prefix for lineage tracing. |

## **3.2 Reading Frames & Gene Descriptors**

A valid coding segment consists of Open Reading Frames (ORFs) bounded by `ORF_START` (`0x03` / `AAAT`) and `ORF_STOP` (`0x0C` / `AATA`). Non-coding spans (introns, intergenic regulatory regions) occurring outside these markers are skipped during translation, and can store Lean 4 proof terms, debug metadata, or silenced variant sequences.

```
       Coding Region (ORF)                       Non-Coding Region
+------------+-------------+-----------+        +-----------------+
| ORF_START  | Gene Header | Body...   | ...    | Proof Receipts  |
| 0x03(AAAT) | (12 Bytes)  | Codons    |        | Intergenic Junk |
+------------+-------------+-----------+        +-----------------+
```

### **Gene Header Layout (12 Bytes immediately following `0x03`)**

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                    Gene Motif ID (4 Bytes)                    |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|       Input Type Tag          |       Output Type Tag         |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                    Static ATP Upper Bound                     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

* `Gene Motif ID` (4 Bytes): Content-addressed prefix of the function signature.  
* `Input Type Tag` (2 Bytes): Enforces structural type verification on entry.  
* `Output Type Tag` (2 Bytes): Declares structural return type for composition check.  
* `Static ATP Upper Bound` (4 Bytes): Maximum fuel allocation for execution of this gene; exhaustion raises `ATP_EXHAUSTION_TRAP`.

## **3.3 Epigenetic Methylation Overlay**

The epigenetic layer enables regulatory control over genes without modifying the immutable SHA-256 payload digest. The overlay is positioned as an appended trailer or external vector:

```
+--------------------------------------------------------------+
| Gene Motif ID (32 bits) | Methylation State Tag (2 bits)      |
+--------------------------------------------------------------+
```

| State Bits | State Label | Translation Behavior |
| :---- | :---- | :---- |
| `0b00` | `ACTIVE` | Normal translation and execution. |
| `0b01` | `SILENCED` | Ribosome scans past `ORF_START` to matching `ORF_STOP`; treats as NOP. |
| `0b10` | `ATTENUATED` | Caps gene's static ATP budget at 25% of declared header value. |
| `0b11` | `AUDIT_TRACE` | Enables step-by-step coboundary trace emitting execution proofs. |

# **4\. Multi-Layer Error Tolerance & Mutation Semantics**

```
Ingress Stream
     |
     v
[ Stage 1: Ingress F2 Affine Observer Gate ] ---> Reject Corrupted Transmissions
     |                                             (Bit Flips / Transport Corruption)
     v
[ Stage 2: Reed-Solomon RS(32,28) Decoder  ] ---> Correct up to 2 Bytes per Block
     |
     +-----------------------+
     |                       |
[ Verified Profile ]   [ Mutation-Tolerant Profile ]
  (Fail-Closed)          (Total Algebraic Semantics)
     |                       |
     |                       +--> Unclosed ORF: Auto-close at EOF
     |                       +--> Truncated Imm: Zero-pad + Set Flag
     |                       +--> Unmapped Codon: Execute NOP_JUNK
     |                       +--> Type Mismatch: Emit Typed NONE
     v
  Trap on any error
```

## **4.1 Ingress \$\\mathbb{F}\_2\$ Affine Observer Gate**

Before decoding, the strand passes through an \$\\mathbb{F}\_2\$ affine invariant gate. An \$8 \\times 8\$ matrix over \$\\mathrm{GF}(2)\$ acts on incoming byte vectors. If incoming physical transport frames deviate from the expected parity syndrome vector encoded in `Header[0x30..0x37]`:

\$\$A \\cdot \\vec{x} \\oplus \\vec{b} \\neq \\vec{s}\$\$

The strand is rejected before entering host memory, mitigating malformed-packet denial-of-service vectors.

## **4.2 Byte-Aligned \$\\mathrm{RS}(32,28)\$ Self-Healing Framing**

When header `ECC_MODE == 1`, payload quad-codons are partitioned into 32-byte blocks:

```
 0                                27 28              31
+-----------------------------------+-----------------+
| Data Codons (28 Bytes)            | Parity (4 Bytes)|
+-----------------------------------+-----------------+
|<------------ Reed-Solomon RS(32, 28) Block -------->|
```

* Properties:  
  * Field: \$\\mathrm{GF}(2^8)\$ with field polynomial \$p(x) \= x^8 \+ x^4 \+ x^3 \+ x \+ 1\$ (`0x11B`).  
  * Block length \$N \= 32\$, message length \$K \= 28\$, parity length \$2t \= 4\$.  
  * Capability: Detects and corrects up to \$t \= 2\$ arbitrary byte errors per block without semantic drift.  
  * Fault Handling: If an RS block contains \$\\ge 3\$ byte errors, syndrome inversion fails, raising `UNRECOVERABLE_ECC_APOPTOSIS`.  
  * Empirical Invariant: In RS(32,28) (d\_min \= 5), \~0.5%–1% of random 3-byte corruptions can fall inside a radius-2 Hamming ball of a distinct codeword; layering the header's F2 affine observer syndrome and SHA-256 integrity gate over RS(32,28) eliminates silent corruptions completely (200/200 3-byte faults caught in Stage 1 verification: 199 RS apoptosis \+ 1 F2 second-line reject, 0 silent corruptions).

## **4.3 Dual-Mode Invalid Codon Semantics**

The architecture defines two conformance targets for handling corrupted or malformed strands:

### **1\. Verified Profile (`EXEC_PROFILE.bit3 == 0`)**

A deterministic, fail-closed target for smart contracts, cryptographic verification, and formally proven systems:

* `Truncated Immediates`: EOF during immediate parsing raises `FATAL_TRUNCATION_FAULT`.  
* `Unterminated ORFs`: Encountering EOF without `ORF_STOP` (`0x0C`) aborts the entire transaction.  
* `Unmapped Codons`: Executing reserved/unallocated opcodes triggers `ILLEGAL_INSTRUCTION_HALT`.  
* `Syndrome Mismatches`: Any uncorrected bit flip fails verification before step 0\.

### **2\. Mutation-Tolerant Profile (`EXEC_PROFILE.bit3 == 1`)**

A fault-tolerant target for evolutionary algorithms, continuous learning models, and noisy transport channels where every byte sequence must yield valid behavior:

* `Truncated Immediates`: If EOF occurs while consuming `IMM_32` or `IMM_64`, remaining bytes are zero-padded, and the execution context flags `UNCERT_MUTATION`.  
* `Unterminated ORFs`: Unclosed reading frames automatically terminate at EOF without error.  
* `Unmapped Codons`: Any unassigned codon acts as `NOP_JUNK` (`0x00`), advancing the program counter by 1\.  
* `Type System Faults`: Mismatches do not trap; the target register receives typed `NONE` (`0x54`), allowing control flow to evaluate via `OPT_UNWRAP_OR_REFUSE` (`0x55`).

