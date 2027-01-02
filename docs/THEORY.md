# vDNA-Lang — Mathematical Foundations and Core Invariants

This document preserves the governing mathematical formulation extracted from `README.md`. For full specifications, see [../00_vDNA_Charter_and_Invariant_Registry.md](../00_vDNA_Charter_and_Invariant_Registry.md), [../01_Codon_ISA_and_Framing_Spec.md](../01_Codon_ISA_and_Framing_Spec.md), and [../02_Ribosome_Contract_and_Execution_Model.md](../02_Ribosome_Contract_and_Execution_Model.md).

## 1. Quaternary Alphabet and $\mathrm{GF}(2^8)$ Quad-Codon Bijection (`SYN-01`, `SYN-03`)

Every 8-bit quad-codon byte $c \in [\texttt{0x00}, \texttt{0xFF}]$ packs four 2-bit bases $b_i \in \{A=00, C=01, G=10, T=11\}$ MSB-first and maps bijectively to $\mathrm{GF}(2^8) \cong \mathbb{F}_2[x]/(x^8 + x^4 + x^3 + x + 1)$ (`0x11B`):

$$c = (b_3 \ll 6) \mid (b_2 \ll 4) \mid (b_1 \ll 2) \mid b_0, \qquad \operatorname{comp}(c) = c \oplus \texttt{0xFF}, \qquad \operatorname{comp}(\operatorname{comp}(c)) = c$$

Executable instructions reside strictly inside explicit reading-frame delimiters `ORF_START` (`0x03` / `AAAT`) through `ORF_STOP` (`0x0C` / `AATA`). Intergenic and intronic spans carry proofs or metadata with zero effect on evaluation. Dynamic gene regulation lives in an external 2-bit epigenetic methylation overlay (`ACTIVE`, `SILENCED`, `ATTENUATED`, `AUDIT_TRACE`), leaving the immutable SHA-256 strand digest unchanged.

## 2. Three Inherited Universal SAVCE Laws

1. **Zero-Float Purity (`contains_float == False`):** Uses exact integers, `*_ppm`, reduced rationals, and saturating ties-to-even Q16.16 arithmetic (SAVCE T-14):
   $$a \otimes_{16} b = \operatorname{sat}_{32}\!\left(\operatorname{round\_half\_even}\!\left(\frac{a \cdot b}{2^{16}}\right)\right)$$
   Bans IEEE-754 floating-point instructions, `libm`, and raw-token JSON float literals (preventing JavaScript `Number.isInteger(0.0)` ambiguity).
2. **Fitted $\neq$ Certified Authority Separation:** Receiver-local membrane policy overrides strand header intent flags; all execution budgets are pre-metered in integer ATP bounded by `ResourceVector`.
3. **Refusal Honesty and Self-Healing ECC:** Equator-straddling $S^3$ states ($|q.w| \le \varepsilon \ggg 1$), sheaf obstructions ($H^1(X,\mathcal{F}) \neq 0$), and ATP exhaustion trap fail-closed (`REFUSE_ABSTAIN`, `APOPTOSIS_HALT`). Physical frames correct up to 2 arbitrary byte faults per 32-byte block via systematic $\mathrm{RS}(32, 28)$ over $\mathrm{GF}(2^8)$ ($d_{\min} = 5$) and fail closed on 3+ faults.

## 3. Tri-Modal Composable Execution (`EVL-01`)

- **Profile A (Minimal Sequential Transcription):** Structured stack machine in zero-import `wasm32` (`17,881 B`) and C11; unbounded loops and jumps are forbidden.
- **Profile B (Reversible $2I$-Feistel):** Bijective state evolution over the 120-element binary icosahedral group $2I \subset \mathrm{Sp}(1)$ (`14.4 KiB` L1 Cayley table) with zero-residual rollback and ADE Molien spectral check $P(t) = (1 + t^{30}) / ((1 - t^{12})(1 - t^{20}))$:
  $$(L_{k+1}, R_{k+1}) = \bigl(R_k,\; L_k \cdot F_k(R_k, \text{event\_bits})\bigr)$$
- **Profile C (Parallel CRN Dataflow):** Church–Rosser confluent motif reactions $\{M_\alpha, M_\beta\} \xrightarrow{\text{Gene}_k} \{M_\gamma, M_\delta\}$ with deterministic counter PRNG `SHA256_CTR_64(seed, compartment_id, tick, lane_id)` and integer-only WGSL `(lo_u32, hi_u32)` 64-bit limbs.
