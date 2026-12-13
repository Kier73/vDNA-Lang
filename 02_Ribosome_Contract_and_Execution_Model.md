# **vDNA-Lang — Host Ribosome Contract, Execution Model & Cross-Target Lowering Architecture (Draft v0.1)**

* **Project:** vDNA-Lang  
* **Parent Charter:** [00\_vDNA\_Charter\_and\_Invariant\_Registry](https://docs.google.com/document/d/1I64N59gmeIDx3GyaCfEzWqHd798pk0MllI4hlaKI3OQ/edit)  
* **Companion Specs:** [01\_Codon\_ISA\_and\_Framing\_Spec](https://docs.google.com/document/d/1EG_pn7WEJO1ZejTiI4bAOFpf6KzA4dupjhepSHTSqfI/edit), [03\_Verification\_and\_Conformance\_Plan](https://docs.google.com/document/d/1oHJMWHhTW3WsCwFkK4LA0Q3cxqPLb-7zv-Zm4BXWeFk/edit)  
* **Status:** Stage 1 Implemented & Certified (v0.1)  
* **Governing Reuse Anchors:** Structural-Vision RealizerRegistry, The Virtual Layer (VLKC / vl-wasm), R-CPU (triplet.py / psa.py), FileVisor (Headless Recovery Lineage), SAVCE Stage 20–24 Unified Quorums

# **1\. The Host Ribosome Contract (RealizerRegistry Architecture)**

vDNA-Lang achieves genuine hardware agnosticism by enforcing a strict bifurcation between the portable Genome Intermediate Representation (Genome IR) and concrete execution backends, designated as Host Ribosomes. This boundary reuses Structural-Vision's Realizer architecture: the compiler front-end emits pure, invariant-verified biological codon sequences, while target environments implement a standardized, zero-ambient-authority execution contract.

Every Host Ribosome registers with the runtime environment by publishing an immutable descriptor document. Host platforms cannot execute arbitrary machine instructions directly from a strand; they must route evaluation through an instantiated ribosome that adheres to this schema.

## **RealizerSpec Descriptor**

```
{
  "$schema": "https://vdna-lang.org/schemas/realizer-spec-v1.json",
  "ribosome_id": "org.vdna-lang.ribosome.wasm32.minimal",
  "version": "0.1.0",
  "supported_profiles": [
    "SEQUENTIAL_TRANSCRIPTION",
    "REVERSIBLE_2I_FEISTEL"
  ],
  "supported_codon_banks": [0, 1, 2, 3, 4, 5, 6, 7],
  "numerical_semantics": "exact-zero-float",
  "max_compartment_bytes": 67108864,
  "binary_sha256": "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
}
```

The descriptor establishes bounded verification constraints prior to execution: `numerical_semantics` must guarantee `"exact-zero-float"` (prohibiting IEEE 754 non-deterministic operations, rounding modes, and standard library transcendentals), while `supported_codon_banks` defines the instruction repertoire the target is certified to lower.

## **Mandatory Lifecycle Interface**

A compliant Host Ribosome exposes exactly five lifecycle operations. These entry points completely encapsulate initialization, resource budgeting, translation, algebraic verification, and architectural migration.

```
+-------------------------------------------------------------------------------+

|                           HOST RIBOSOME CONTRACT                              |
|---|
|  1. preflight_supports(strand_header, intention, caps) -> ALLOW | REFUSE       |
|  2. estimate_resources(strand, inputs)                 -> ResourceVector      |
|  3. execute(strand, epigenetic, inputs, caps, atp)     -> RibosomeResponse    |
|  4. independent_verify(request, response)              -> PASS | COUNTEREX    |
|  5. checkpoint() / validate_checkpoint() / restore()   -> Lineage Snapshot    |
+-------------------------------------------------------------------------------+
```

### **1\. preflight\_supports(strand\_header, intention, caps) \-\> ALLOW \| REFUSE(reason)**

Evaluates the strand's structural metadata against the ribosome's advertised `RealizerSpec`. It enforces:

* Compatibility between requested execution profiles and host capabilities.  
* The presence of a valid \$F\_2\$ ingress certificate verifying framing parity (Reed-Solomon and BCH sanity).  
* Match between requested object capabilities and host-granted capabilities. Failure immediately yields `REFUSE` with an explicit failure enum without allocating compartment buffers.

### **2\. estimate\_resources(strand, inputs) \-\> ResourceVector**

Computes deterministic, worst-case upper bounds on execution requirements prior to scheduling:

\$\$\\text{ResourceVector} \= \\langle \\text{compute\_ops}, \\text{memory\_bytes}, \\text{bytes\_read}, \\text{verification\_ops}, \\text{recovery\_ops}, \\text{latency\_ns} \\rangle\$\$

The caller must fund the compartment's Adenosine Triphosphate (ATP) allocation to cover or exceed these upper bounds. If the caller's available balance is less than `compute_ops`, admission is denied.

### **3\. execute(strand, epigenetic\_overlay, inputs, caps, atp\_budget) \-\> RibosomeResponse**

Executes the decoded codons within an isolated compartment. All side effects are confined to explicit capability channels. Returns:

* Deterministic output payload.  
* Actual consumed `ResourceVector`.  
* Domain-separated zero-float `ObservationReceipt`, containing the final linear state root and cryptographic execution trace.

### **4\. independent\_verify(request, response) \-\> PASS \| COUNTEREXAMPLE**

Executes an out-of-band replay or algebraic witness check. An auditor or secondary engine verifies that applying `request` under the constraints yields `response.state_root` without executing unmetered host code. Discrepancies generate a machine-readable `COUNTEREXAMPLE` trace isolating the diverging codon index.

### **5\. checkpoint() / validate\_checkpoint(snap) / restore(snap)**

Implements FileVisor-style headless recovery lineage. The runtime state is serialized strictly as an invariant-governed tuple:

\$\$\\text{Snapshot} \= \\langle \\text{strand\_digest}, \\text{epigenetic\_digest}, \\text{compartment\_state\_digest}, \\text{wal64\_tip}, \\text{atp\_remaining} \\rangle\$\$

Raw host stack frames, register files, and native memory pointers are strictly prohibited. A snapshot generated on a wasm32 minimal profile restores onto an AVX-512 or WebGPU ribosome with bit-level equivalence.

---

# **2\. Three Composable Execution Profiles**

vDNA-Lang defines three composable operational execution profiles. A single unified Genome IR targets all three profiles without source modifications.

```
                         GENOME IR STRAND
                                |
        +-----------------------+-----------------------+
        |                                               |
        v                                               v
+-----------------------+                       +-----------------------+
|  PROFILE A: MINIMAL   |                       | PROFILE B: REVERSIBLE |
|  Sequential Baseline  |                       |  2I-Feistel Balanced  |
|  - Zero-import C11    |                       |  - Exact Cayley Table |
|  - ~20 KiB wasm32     |                       |  - 0 Residual Rollback|
+-----------------------+                       +-----------------------+
        |                                               |
        +-----------------------+-----------------------+
                                |
                                v
                        +-----------------------+
                        |  PROFILE C: DATAFLOW  |
                        | Parallel Reactive CRN |
                        | - Multi-Lane SIMD/GPU |
                        | - Confluent Motifs    |
                        +-----------------------+
```

## **2.1 Profile A — Minimal Transcription Ribosome (Universal Readability Baseline)**

* **Semantics:** Operates as a single-cursor structured interpreter traversing Open Reading Frames (ORFs) sequentially. Uses an explicit, bounded value stack (maximum depth: 1024 words of 64-bit width) and fixed local compartment slots indexed via Bank 0 / Bank 1 codons.  
* **Control Flow:** Enforces structured block encapsulation using `BLOCK_BEGIN`, `BLOCK_END`, `IF_EXACT`, and `LOOP_ATP_BOUNDED`. Arbitrary forward or backward jumps (`goto`) are invalid at the bytecode level. Every loop back-edge decrements ATP; execution halts automatically if the counter reaches zero.  
* **Footprint Target:** The reference implementation fits within fewer than 400 lines of standard C11 or vanilla ECMAScript. It compiles to an unlinked, zero-import WebAssembly module (`vl_wasm.wasm`) measuring approximately 20 KiB. This guarantees that any environment capable of reading bytes can execute vDNA-Lang.

## **2.2 Profile B — Reversible 2I-Feistel Ribosome (Transactional & Speculative)**

* **Semantics:** Structures all gene transitions as bijective state steps over an exact Feistel register pair \$(L, R) \\in 2I \\times 2I\$, where \$2I\$ represents the 120-element Binary Icosahedral Group derived from R-CPU `triplet.py` and SAVCE Combination 7\. The state evolution follows:

\$\$(L\_{k+1}, R\_{k+1}) \= (R\_k, L\_k \\cdot F\_k(R\_k, \\text{event\_bits}))\$\$

Here, the round function \$F\_k\$ maps intermediate data into a group action evaluated over a 14,400-byte precomputed integer Cayley table. The table fits completely within Level 1 data cache (L1d) and uses zero floating-point operations.

* **Uncomputation & Rollback:** Because group multiplication in \$2I\$ is invertible (\$\\forall g \\in 2I, \\exists g^{-1} \\in 2I\$ such that \$g \\cdot g^{-1} \= e\$), any sequence of operations can be run in reverse. Destructive or lossy operations (such as branch collapse, quarantine transitions, or speculative evaluation) are undone along the inverse Feistel trajectory without maintaining trace logs, yielding 0 residual bits.  
* **Spectral Sanity Check:** Feistel trajectories are sealed using the Lean-verified \$O(N)\$ integer ADE Gorenstein Molien coin-change recurrence \$(c\_0, c\_1, \\dots, c\_{120})\$. This recurrence acts as an invariant zero-float sanity check over the execution trace:

P(t) \= (1 \+ t^30) / ((1 \- t^12)(1 \- t^20))

The exact O(N) integer coin-change recurrence evaluates as c\[0\] \= 1, c\[30\] \+= 1, followed by dynamic programming additions c\[n\] \+= c\[n \- 12\] and c\[n\] \+= c\[n \- 20\]. Any divergence between the observed register spectrum and the integer partition invariant flags silent data corruption or execution tampering.

## **2.3 Profile C — Parallel Expression / Dataflow Ribosome (WebGPU / SIMD / Distributed)**

* **Semantics:** Compartments function as Chemical Reaction Networks (CRNs) or dataflow graphs. Genes are pure reactive operators triggered concurrently whenever matching content-addressed motif sets appear in the compartment's shared substrate pool:

\$\${M\_{\\alpha}, M\_{\\beta}} \\xrightarrow{\\text{Gene}*k} {M*{\\gamma}, M\_{\\delta}}\$\$

* **Confluence Guarantee:** Compartments prohibit shared mutable memory across execution lanes. Because transformations consume immutable, content-addressed motifs and emit new immutable motifs, execution is Church-Rosser confluent. The final compartment state is invariant to the scheduling order of parallel lanes.  
* **Deterministic Parallel PRNG:** Stochastic reactions must consume explicit pseudorandom sequences generated via:

\$\$\\text{PRNG}\_{\\text{lane}} \= \\text{SHA256\_CTR\_64}(\\text{seed}, \\text{compartment\_id}, \\text{tick}, \\text{lane\_id})\$\$

Hardware-based random number generators, wall-clock time, and thread-race arbitration are strictly prohibited.

---

# **3\. Cross-Target Lowering Matrix**

## **Cross-Target Architecture Matrix**

| Architectural Dimension | WebAssembly (wasm32) | WebGPU (WGSL) | Native C11 / Rust (AVX-512) | Synthesizable Verilog-2001 |
| :---- | :---- | :---- | :---- | :---- |
| **Primary Execution Profile** | Profile A (Minimal Transcription) | Profile C (Parallel Dataflow) | Profile A, B, C (Hybrid Vector) | Profile B (Moore-Quotient FSM) |
| **Arithmetic / 64-Bit Realization** | Native `i32` / `i64` integer ALU | Emulated `lo_u32`/`hi_u32` double-word macros | Hardware native 64-bit & SIMD vector lanes | Hardwired logic paths; multiplier-free address generation |
| **Memory / Compartment Model** | Sandboxed linear memory arena (64 KiB pages) | Uniform / Storage buffers; workgroup shared tiling | Isolated POSIX/Win32 heap regions (`mmap` / `VirtualAlloc`) | Dedicated BRAM dual-port blocks; segmented registers |
| **ECC & Cryptographic Acceleration** | Software bit-parallel shifts & lookup tables | Workgroup bitwise integer primitives | Native `vpternlogq`, `vgf2p8*`, `sha256rnds2` | Dedicated parallel XOR routing trees |
| **Verified Bit-Identity Guarantees** | Exact match with pure C reference | Bit-identical via double-word integer arithmetic | Strict zero-float binary layout | Exact transition-cycle parity with pure simulator |

## **Concrete Engineering Specifications**

### **WebAssembly (wasm32, Zero-Import)**

* Operates strictly in linear memory with zero external imports (`(import "env" ...)` is disallowed).  
* Exposes four pure ABI functions: `vdna_init()`, `vdna_step()`, `vdna_checkpoint()`, and `vdna_restore()`.  
* Transporter channels are mapped to explicit buffer pointers passed into `vdna_step()` rather than host-injected system calls.  
* Linear memory growth is strictly bounded by the `max_compartment_bytes` declared in the `RealizerSpec`.

### **WebGPU (WGSL Compute Shaders)**

* Standard WGSL lacks native 64-bit integer (`u64`/`i64`) support, and floating-point implementations vary across hardware vendors. Consequently, WebGPU ribosomes run entirely using integer shaders operating on unsigned 32-bit types (`u32`).  
* 64-bit arithmetic is synthesized using canonical double-word representations:

```
struct U64 {
  lo: u32,
  hi: u32,
};

fn add_u64(a: U64, b: U64) -> U64 {
  let lo = a.lo + b.lo;
  let carry = select(0u, 1u, lo < a.lo);
  let hi = a.hi + b.hi + carry;
  return U64(lo, hi);
}
```

* Fixed-point Q16.16 multiplication, bitwise shifts, and SHA-256 receipts use these double-word primitives.  
* Storage buffers store read-only codon streams; the 14.4 KiB \$2I\$ Cayley table is loaded into `var<workgroup>` memory shared across invocation threads.  
* Bank 7 `HINT_WORKGROUP_SHARED` codons drive workgroup local tiling without altering program semantics.

### **Native C11 / Rust (vl-core, AVX-512 / NEON)**

* Native compilation applies strict compilation flags: `-mno-avx512fp16`, `-mno-sse2fp`, zero scalar floating-point instructions, and omission of `libm`.  
* Translates certified SAVCE kernels directly to hardware instructions:  
  * `GF2_AFFINE_8X8` lowers to `vgf2p8affineqb`  
  * `GF256_MUL` lowers to `vgf2p8mulb`  
  * `BIT_TERNLOG` lowers to `vpternlogq`  
  * `BIT_POPCNT` lowers to `vpopcntq`  
  * `2I_MUL` lowers to `vpgatherdd` / `vpermb`  
* Execution uses `sha256rnds2` for SHA-256 state updates. Transitions between legacy SSE and AVX-512 must execute an explicit `_mm256_zeroupper()` instruction (`vzeroupper`) to eliminate pipeline penalties:

```
// Mandatory AVX-512 to Legacy Transition Cleanliness
static inline void vdna_sha256_block_avx512(uint32_t state[8], const uint8_t data[64]) {
    // AVX-512 state preparation ...
    _mm256_zeroupper(); // Enforce transition hygiene (SAVCE Stage 21.2)
    // Execute hardware SHA-NI instructions
    // ...
}
```

### **Synthesizable Verilog-2001 RTL**

* Stage 1 Implementation Bundle: vdna\_ribosome.c (46,120 B zero-float C11 ELF, 0 FP ops, 0 mov\*p\[sd\], libc.so.6 only) and vdna\_wgsl\_limbs.wgsl (0 float tokens) are now implemented and certified.  
* Moore-quotient partition refinement (ONP-001/INTENT-001, Task T-08) collapses compartment state machines into minimal zero-latch finite state machines (FSMs).  
* Fast Walsh-Hadamard Transform (`FWHT_BUTTERFLY_STEP`, Bank 3\) and group lookups (`2I_MUL`, Bank 4\) synthesize without hardware multipliers. Addressing logic evaluates using shift-and-subtract operations:

\$\$\\text{addr}(a, b) \= (a \\ll 7\) \- (a \\ll 3\) \+ b \= 120a \+ b\$\$

* State transitions synthesize purely into dual-port Block RAM (BRAM) read access, completing in a single clock cycle.

---

# **4\. Membrane Capabilities, Metabolic Metering (ATP) & Apoptosis**

Compartments maintain strict isolation. They interact with external storage, time, and sibling compartments solely through object-capability transporters injected during initialization.

```
+---------------------------------------------------------------------------------------+
|                                COMPARTMENT MEMBRANE                                   |
|                                                                                       |
|  [ Strand / Epigenetic Code ] ---> Consumes ATP per Codon Step                        |
|                                                                                       |
|  TRANSPORTER GATES:                                                                   |
|    - RANGE_READ       ---> Validates ETag & Range Bounds   ---> FileVisor Cache       |
|    - RECEIPT_APPEND   ---> Formats WAL64 Frame             ---> Local WAL Log         |
|    - CHRONON_TICK     ---> Reads Monotonic Step Counter     ---> Runtime Engine        |
|    - QUORUM_SEND      ---> Signs Payload (Ed25519)         ---> mTLS 1.3 Outbox       |
|                                                                                       |
|  ANOMALY DETECTED?                                                                    |
|    - ATP Depleted / ECC Error / Sheaf H¹ != 0                                         |
|    ===> Trigger Compartment Apoptosis & Rollback                                      |
+---------------------------------------------------------------------------------------+
```

## **Object-Capability Transporter Table**

| Transporter Identifier | Channel Type | Required Capabilities | Operational Contract |
| :---- | :---- | :---- | :---- |
| `RANGE_READ` | Ingress | `CAP_STORAGE_READ` | Issues HTTP-206 byte-range read against FileVisor storage using strong ETags. Returns validated payload or fails closed. |
| `RECEIPT_APPEND` | Egress | `CAP_WAL_WRITE` | Appends a structured 64-bit write-ahead log record (`WAL64`) to storage. The operation is atomic and unbuffered. |
| `CHRONON_TICK` | Ingress | `CAP_CLOCK_MONOTONIC` | Returns the current execution tick from the runtime's deterministic logical clock. Wall-clock time access is denied. |
| `QUORUM_SEND` | Duplex | `CAP_NETWORK_PEER` | Dispatches an Ed25519-signed contribution via mTLS 1.3 to SAVCE quorum peers. Payload must pass local schema checks. |

Any access to unlisted transporters triggers an immediate `CAPABILITY_REFUSED` fault, terminating compartment execution.

## **Metabolic ATP Cost Schedule**

Execution consumes Adenosine Triphosphate (ATP) units deterministically. Every codon specifies an integer execution cost; dynamic pricing models and non-deterministic clock counts are prohibited.

| Codon Classification | Representative Codons | Base ATP Cost | Metering Notes |
| :---- | :---- | :---- | :---- |
| **Control & Stack** | `NOP`, `DROP`, `DUP`, `SWAP` | 1 | Stack manipulation, bounds validation. |
| **Basic Arithmetic** | `ADD_I64`, `SUB_I64`, `Q16_MUL` | 2 | Zero-float 64-bit integer ALU operations. |
| **Nonlinear / Group** | `GF256_MUL`, `2I_MUL`, `FWHT_STEP` | 4 | \$GF(2^8)\$ multiplication and \$2I\$ group lookup steps. |
| **Cryptographic Primitives** | `SHA256_COMPRESS`, `SHEAF_CHECK` | 16 | Transform steps, Molien invariant integrity validations. |
| **Membrane Transporter** | `TRANSPORTER_DISPATCH` | Dynamic | Set by `estimate_resources()`: base cost (64) \+ byte-length fee. |

## **Localized Apoptosis & Autophagy Protocol**

If an invariant is violated, the compartment executes its self-termination protocol:

```
        CRITICAL FAULT DETECTED
  (ATP Depleted / ECC Failure / Sheaf H¹ != 0)
                   |
                   v
   +-------------------------------+
   |   1. HALT EXECUTION STATE     |
   |   Block further input frames  |
   +-------------------------------+
                   |
                   v
   +-------------------------------+
   |   2. 2I-FEISTEL UNCOMPUTE     |
   |  Rollback to prior checkpoint |
   |  (Profile B zero-residual)    |
   +-------------------------------+
                   |
                   v
   +-------------------------------+
   |   3. EMIT APOPTOSIS RECEIPT   |
   |  Append signed receipt to WAL |
   |  Transition status to ISOLATE |
   +-------------------------------+
                   |
                   v
   +-------------------------------+
   |   4. SIBLING PRESERVATION     |
   |  Siblings run uninterrupted   |
   |  Optional: Kur-v3 Autophagy   |
   +-------------------------------+
```

### **1\. Trigger Conditions**

Apoptosis is initiated immediately upon encountering any of the following conditions:

* Compartment ATP reaches 0 (`METABOLIC_EXHAUSTION`).  
* State transition fails boundary checks (`EQUATOR_GUARD_REFUSAL`).  
* Memory scrub detects an unrecoverable 3-byte fault (`UNRECOVERABLE_ECC`).  
* Boundary sheaf cohomology verification detects an obstruction (\$H^1 \\neq 0\$).  
* A codon invokes an unauthorized transporter channel (`CAPABILITY_REFUSED`).

### **2\. Immediate Compartment Halt**

Instruction pointer updates, state mutations, and transporter emissions cease instantly. If Profile B is active, the ribosome engages its reverse Feistel trajectory, systematically rolling back intermediate states to the last valid lineage checkpoint with zero residual bits.

### **3\. Apoptosis Receipt Emission**

The engine constructs a cryptographically signed zero-float receipt documenting the failure:

\$\$\\text{Receipt} \= \\langle \\text{compartment\_id}, \\text{fault\_code}, \\text{wal64\_tip}, \\text{failed\_codon\_offset}, \\text{witness\_digest} \\rangle\$\$

This receipt is committed directly to the WAL64 append stream, and the compartment state is permanently marked `ISOLATE`.

### **4\. Sibling Isolation & Autophagy Recovery**

Sibling compartments continue executing without interruption; execution faults do not cascade across membranes. If an extended power disruption or systemic crash occurs, macro-state continuity is restored from lineage snapshots using the Kur-v3 and DD-SC-v2 pure-Q16.16 autophagy anchors (SAVCE Combination 10). Re-executing intact log segments brings surviving nodes back into quorum convergence.