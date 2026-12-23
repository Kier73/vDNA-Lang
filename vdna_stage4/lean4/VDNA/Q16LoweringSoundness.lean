/-
  vDNA-Lang Stage 22 Formal Proof Module: Zero-Float Q16.16 -> vDNA-Lang ISA Lowering Soundness
  Proves bit-exact equivalence between `tempsynth/q16.py` semantics (`q16_add_sat`,
  `q16_mul_tie_even`, and all 5 tropical activations `linear`, `relu`, `step`, `hard_tanh`,
  `pwl_tanh`) and the exact vDNA-Lang stack-machine opcode sequences emitted by
  `tempsynth/lowering.py` for ALL `Int32` inputs `x ∈ [-2^31, 2^31 - 1]`.

  Zero `sorry`, zero `axiom`, zero `Float`.
-/
namespace VDNA
namespace Q16LoweringSoundness

/-! ## 1. Exact Int32 & Q16.16 Fixed-Point Arithmetic (`tempsynth/q16.py`) -/

def Q16_SCALE : Int := 65536
def Q16_HALF : Int := 32768
def Q16_THREE_HALVES : Int := 98304
def I32_MIN : Int := -2147483648
def I32_MAX : Int := 2147483647

def isInt32 (x : Int) : Prop :=
  I32_MIN ≤ x ∧ x ≤ I32_MAX

def clampI32 (x : Int) : Int :=
  if x > I32_MAX then I32_MAX
  else if x < I32_MIN then I32_MIN
  else x

theorem clampI32_in_i32 (x : Int) : isInt32 (clampI32 x) := by
  unfold isInt32 clampI32 I32_MIN I32_MAX
  by_cases h1 : x > 2147483647
  · simp [h1]
  · by_cases h2 : x < -2147483648
    · simp [h1, h2]
    · simp only [h1, h2, ↓reduceIte]; omega

theorem clampI32_of_isInt32 (x : Int) (hx : isInt32 x) : clampI32 x = x := by
  unfold isInt32 I32_MIN I32_MAX at hx
  unfold clampI32 I32_MIN I32_MAX
  split
  · omega
  · split
    · omega
    · rfl

/-- Exact saturating signed 32-bit Q16.16 addition (`tempsynth.q16.q16_add_sat`). -/
def q16AddSat (a b : Int) : Int :=
  clampI32 (a + b)

/-- Exact saturating signed 32-bit Q16.16 subtraction (`tempsynth.q16.q16_sub_sat`). -/
def q16SubSat (a b : Int) : Int :=
  clampI32 (a - b)

/-- Exact signed 32-bit wrapping multiplication (`OP_I32_MUL`). -/
def wrapI32 (x : Int) : Int :=
  let m := x % 4294967296
  if m ≥ 2147483648 then m - 4294967296 else m

theorem wrapI32_of_isInt32 (x : Int) (hx : isInt32 x) : wrapI32 x = x := by
  unfold isInt32 I32_MIN I32_MAX at hx
  unfold wrapI32
  dsimp only
  split <;> omega

/-- Exact Q16.16 round-to-nearest ties-to-even multiplication with Int32 saturation,
    bit-identical to `tempsynth/q16.py:q16_mul_tie_even`, `vdna_ref.py:q16_mul_tie_even`,
    `vdna_vm_v3.wasm:q16_mul_tie_even`, and `vdna_q16_mul_tie_even.v`. -/
def q16MulTieEven (a b : Int) : Int :=
  let prod := a * b
  let neg := prod < 0
  let ap : Nat := prod.natAbs
  let q0 : Nat := ap / 65536
  let rem : Nat := ap % 65536
  let q : Nat :=
    if rem > 32768 ∨ (rem = 32768 ∧ q0 % 2 = 1) then q0 + 1 else q0
  let res : Int := if neg then -(Int.ofNat q) else Int.ofNat q
  clampI32 res

/-- Exact fused Q16.16 multiply-accumulate (`tempsynth.q16.q16_mac_tie_even`). -/
def q16MacTieEven (acc w x : Int) : Int :=
  q16AddSat acc (q16MulTieEven w x)

theorem q16AddSat_in_i32 (a b : Int) : isInt32 (q16AddSat a b) :=
  clampI32_in_i32 (a + b)

theorem q16MulTieEven_in_i32 (a b : Int) : isInt32 (q16MulTieEven a b) :=
  clampI32_in_i32 _

theorem q16MacTieEven_in_i32 (acc w x : Int) : isInt32 (q16MacTieEven acc w x) :=
  q16AddSat_in_i32 _ _

theorem q16MulTieEven_comm (a b : Int) : q16MulTieEven a b = q16MulTieEven b a := by
  unfold q16MulTieEven
  rw [Int.mul_comm a b]

/-- Concrete certified ties-to-even rounding & extreme Int32 saturation witnesses. -/
theorem q16MulTieEven_ties_to_even_witnesses :
    q16MulTieEven 1 32768 = 0 ∧
    q16MulTieEven 3 32768 = 2 ∧
    q16MulTieEven (-1) 32768 = 0 ∧
    q16MulTieEven (-3) 32768 = -2 ∧
    q16MulTieEven I32_MIN I32_MIN = I32_MAX ∧
    q16MulTieEven I32_MIN I32_MAX = I32_MIN := by
  decide

/-! ## 2. Exact Branchless Tropical Q16.16 Activations (`tempsynth/q16.py:q16_activate`) -/

inductive Q16Activation where
  | linear
  | relu
  | step
  | hardTanh
  | pwlTanh
  deriving DecidableEq, Repr

def q16Max (a b : Int) : Int := if a ≥ b then a else b
def q16Min (a b : Int) : Int := if a ≤ b then a else b

def q16Activate (act : Q16Activation) (x : Int) : Int :=
  let xc := clampI32 x
  match act with
  | .linear => xc
  | .relu => q16Max xc 0
  | .step =>
      let xp1 := clampI32 (xc + 1)
      let pos := q16Max xp1 0
      let bit := q16Min pos 1
      bit * Q16_SCALE
  | .hardTanh =>
      q16Min (q16Max xc (-Q16_SCALE)) Q16_SCALE
  | .pwlTanh =>
      let c1 := q16Min (q16Max xc (-Q16_HALF)) Q16_HALF
      let c2 := q16Min (q16Max xc (-Q16_THREE_HALVES)) Q16_THREE_HALVES
      q16AddSat (q16MulTieEven c1 Q16_HALF) (q16MulTieEven c2 Q16_HALF)

/-- **Branchless Step Identity Theorem (All `Int32` Inputs, Including `I32_MIN` & `I32_MAX`):**
    The saturating tropical expression `65536 * min(1, max(0, clamp_i32(x + 1)))` equals
    `65536` iff `x ≥ 0` and `0` iff `x < 0` for EVERY `x ∈ [-2^31, 2^31 - 1]`. -/
theorem step_branchless_iff_nonneg (x : Int) (hx : isInt32 x) :
    q16Activate .step x = if x ≥ 0 then Q16_SCALE else 0 := by
  have hcx : clampI32 x = x := clampI32_of_isInt32 x hx
  unfold isInt32 I32_MIN I32_MAX at hx
  unfold q16Activate
  rw [hcx]
  unfold clampI32 q16Max q16Min Q16_SCALE I32_MIN I32_MAX
  dsimp only
  by_cases hge : x ≥ 0
  · simp only [hge, ↓reduceIte]
    by_cases hmax : x + 1 > 2147483647
    · simp [hmax]
    · by_cases hmin : x + 1 < -2147483648
      · omega
      · simp only [hmax, hmin, ↓reduceIte]
        have hpos : x + 1 ≥ 0 := by omega
        have hle : ¬(x + 1 ≤ 1) ∨ x + 1 = 1 := by omega
        simp only [hpos, ↓reduceIte]
        by_cases h1 : x + 1 ≤ 1
        · simp only [h1, ↓reduceIte]; omega
        · simp [h1]
  · simp only [hge, ↓reduceIte]
    have hnotmax : ¬(x + 1 > 2147483647) := by omega
    have hnotmin : ¬(x + 1 < -2147483648) := by omega
    simp only [hnotmax, hnotmin, ↓reduceIte]
    by_cases hpos : x + 1 ≥ 0
    · have hzero : x + 1 = 0 := by omega
      simp [hzero]
    · simp [hpos]

theorem q16Activate_in_i32 (act : Q16Activation) (x : Int) : isInt32 (q16Activate act x) := by
  have hcx := clampI32_in_i32 x
  cases act with
  | linear =>
      unfold q16Activate
      exact hcx
  | relu =>
      unfold q16Activate q16Max
      dsimp only
      unfold isInt32 I32_MIN I32_MAX at hcx ⊢
      by_cases h : clampI32 x ≥ 0
      · simp only [h, ↓reduceIte]; omega
      · simp [h]
  | step =>
      have hstep := step_branchless_iff_nonneg (clampI32 x) hcx
      have hsame : q16Activate .step x = q16Activate .step (clampI32 x) := by
        unfold q16Activate
        rw [clampI32_of_isInt32 (clampI32 x) hcx]
      rw [hsame, hstep]
      unfold isInt32 Q16_SCALE I32_MIN I32_MAX
      by_cases h : clampI32 x ≥ 0 <;> simp [h]
  | hardTanh =>
      unfold q16Activate q16Min q16Max isInt32 Q16_SCALE I32_MIN I32_MAX
      dsimp only
      by_cases h1 : clampI32 x ≥ -65536
      · simp only [h1, ↓reduceIte]
        by_cases h2 : clampI32 x ≤ 65536
        · simp only [h2, ↓reduceIte]; omega
        · simp [h2]
      · simp [h1]
  | pwlTanh =>
      unfold q16Activate
      dsimp only
      exact q16AddSat_in_i32 _ _

/-! ## 3. Exact vDNA-Lang Stack Machine ISA Semantics (`vdna_ref.py` / `vdna_vm_v3.wasm`) -/

inductive VDNAOp where
  | imm32 (v : Int)
  | slotGet (idx : Nat)
  | slotSet (idx : Nat)
  | dup
  | swap
  | i32Mul
  | q16AddSat
  | q16MulTieEven
  | tropMaxAdd
  | tropMinAdd
  deriving DecidableEq, Repr

abbrev SlotBank := Nat → Int

def updateSlot (slots : SlotBank) (idx : Nat) (v : Int) : SlotBank :=
  fun k => if k = idx % 32 then v else slots k

/-- Single-instruction deterministic semantics matching `vdna_ref.py:execute_strand`. -/
def execOp (op : VDNAOp) (stk : List Int) (slots : SlotBank) : Option (List Int × SlotBank) :=
  match op with
  | .imm32 v => some (v :: stk, slots)
  | .slotGet idx => some (slots (idx % 32) :: stk, slots)
  | .slotSet idx =>
      match stk with
      | v :: rest => some (rest, updateSlot slots idx v)
      | [] => none
  | .dup =>
      match stk with
      | v :: rest => some (v :: v :: rest, slots)
      | [] => none
  | .swap =>
      match stk with
      | b :: a :: rest => some (a :: b :: rest, slots)
      | _ => none
  | .i32Mul =>
      match stk with
      | b :: a :: rest => some (wrapI32 (a * b) :: rest, slots)
      | _ => none
  | .q16AddSat =>
      match stk with
      | b :: a :: rest => some (q16AddSat a b :: rest, slots)
      | _ => none
  | .q16MulTieEven =>
      match stk with
      | b :: a :: rest => some (q16MulTieEven a b :: rest, slots)
      | _ => none
  | .tropMaxAdd =>
      match stk with
      | b :: a :: rest => some (q16Max a b :: rest, slots)
      | _ => none
  | .tropMinAdd =>
      match stk with
      | b :: a :: rest => some (q16Min a b :: rest, slots)
      | _ => none

/-- Sequential bytecode program execution on the vDNA-Lang stack machine. -/
def execProg : List VDNAOp → List Int → SlotBank → Option (List Int × SlotBank)
  | [], stk, slots => some (stk, slots)
  | op :: rest, stk, slots =>
      match execOp op stk slots with
      | none => none
      | some (stk', slots') => execProg rest stk' slots'

theorem execProg_append (p1 p2 : List VDNAOp) (stk : List Int) (slots : SlotBank) :
    execProg (p1 ++ p2) stk slots =
      match execProg p1 stk slots with
      | none => none
      | some (stk', slots') => execProg p2 stk' slots' := by
  induction p1 generalizing stk slots with
  | nil => rfl
  | cons op rest ih =>
      simp only [List.cons_append, execProg]
      cases h : execOp op stk slots with
      | none => rfl
      | some st => exact ih st.1 st.2

/-! ## 4. Exact Compiler Emitters Matching `tempsynth/lowering.py` Line-for-Line -/

theorem updateSlot_same (slots : SlotBank) (idx : Nat) (v1 v2 : Int) :
    updateSlot (updateSlot slots idx v1) idx v2 = updateSlot slots idx v2 := by
  funext k
  unfold updateSlot
  by_cases h : k = idx % 32 <;> simp [h]

/-- Exact opcode emission for all 5 tropical activations (`tempsynth/lowering.py:_emit_activation_opcodes`).
    Uses only Stage 1–3 core opcodes (zero `OP_SWAP` dependency; `pwl_tanh` reuses `scratchSlot`,
    which is the neuron's own disjoint target `outSlot` overwritten immediately afterward). -/
def emitActivation (scratchSlot : Nat) : Q16Activation → List VDNAOp
  | .linear => []
  | .relu => [.imm32 0, .tropMaxAdd]
  | .step =>
      [ .imm32 1, .q16AddSat,
        .imm32 0, .tropMaxAdd,
        .imm32 1, .tropMinAdd,
        .imm32 Q16_SCALE, .i32Mul ]
  | .hardTanh =>
      [ .imm32 (-Q16_SCALE), .tropMaxAdd,
        .imm32 Q16_SCALE, .tropMinAdd ]
  | .pwlTanh =>
      [ .slotSet scratchSlot,
        .slotGet scratchSlot,
        .imm32 (-Q16_HALF), .tropMaxAdd,
        .imm32 Q16_HALF, .tropMinAdd,
        .imm32 Q16_HALF, .q16MulTieEven,
        .slotGet scratchSlot,
        .imm32 (-Q16_THREE_HALVES), .tropMaxAdd,
        .imm32 Q16_THREE_HALVES, .tropMinAdd,
        .imm32 Q16_HALF, .q16MulTieEven,
        .q16AddSat ]

/-- **Theorem 1 (Universal Activation Lowering Soundness):**
    For ALL 5 activations `act`, ALL `Int32` inputs `x`, ALL stack tails `stk`, and ALL slot banks
    `slots`, executing `emitActivation scratchSlot act` on `(x :: stk, slots)` produces the EXACT
    bit-identical value `q16Activate act x` on top of `stk` (touching at most `scratchSlot` for
    `pwlTanh`, which is immediately overwritten by `emitNeuron`). -/
theorem emitActivation_sound
    (scratchSlot : Nat) (act : Q16Activation) (x : Int) (hx : isInt32 x)
    (stk : List Int) (slots : SlotBank) :
    execProg (emitActivation scratchSlot act) (x :: stk) slots =
      some (q16Activate act x :: stk,
        match act with
        | .pwlTanh => updateSlot slots scratchSlot x
        | _ => slots) := by
  have hcx : clampI32 x = x := clampI32_of_isInt32 x hx
  cases act with
  | linear =>
      simp [emitActivation, execProg, q16Activate, hcx]
  | relu =>
      simp [emitActivation, execProg, execOp, q16Activate, hcx]
  | step =>
      simp only [emitActivation, execProg, execOp, q16Activate, hcx, q16AddSat]
      have hbit_range : isInt32 (q16Min (q16Max (clampI32 (x + 1)) 0) 1 * Q16_SCALE) := by
        unfold isInt32 q16Min q16Max Q16_SCALE I32_MIN I32_MAX
        split <;> try split <;> omega
      rw [wrapI32_of_isInt32 _ hbit_range]
  | hardTanh =>
      simp [emitActivation, execProg, execOp, q16Activate, hcx]
  | pwlTanh =>
      simp [emitActivation, execProg, execOp, q16Activate, hcx, updateSlot]

/-- Exact dot-product MAC fold (`tempsynth/q16.py:Q16Layer.run_q16`). -/
def foldMacQ16 (inBase : Nat) (slots : SlotBank) (acc : Int) : List (Nat × Int) → Int
  | [] => acc
  | (j, w) :: rest =>
      foldMacQ16 inBase slots (q16MacTieEven acc w (slots ((inBase + j) % 32))) rest

/-- Exact MAC opcode emission (`tempsynth/lowering.py:lower_q16_to_vdna` lines 362-370). -/
def emitMacTerms (inBase : Nat) : List (Nat × Int) → List VDNAOp
  | [] => []
  | (j, w) :: rest =>
      [.imm32 w, .slotGet (inBase + j), .q16MulTieEven, .q16AddSat] ++ emitMacTerms inBase rest

/-- **Theorem 2 (Arbitrary-Length Dot-Product MAC Lowering Soundness):**
    By induction on any sparse/dense weight list `terms`, the emitted vDNA-Lang MAC sequence
    computes `foldMacQ16` identically on the stack for ALL weights, biases, and slot inputs. -/
theorem emitMacTerms_sound
    (inBase : Nat) (terms : List (Nat × Int)) (acc : Int)
    (stk : List Int) (slots : SlotBank) :
    execProg (emitMacTerms inBase terms) (acc :: stk) slots =
      some (foldMacQ16 inBase slots acc terms :: stk, slots) := by
  induction terms generalizing acc with
  | nil =>
      simp [emitMacTerms, foldMacQ16, execProg]
  | cons hd tl ih =>
      rcases hd with ⟨j, w⟩
      simp only [emitMacTerms, foldMacQ16, execProg_append, execProg, execOp]
      exact ih (q16MacTieEven acc w (slots ((inBase + j) % 32)))

theorem foldMacQ16_in_i32 (inBase : Nat) (slots : SlotBank) (acc : Int) (hacc : isInt32 acc)
    (terms : List (Nat × Int)) :
    isInt32 (foldMacQ16 inBase slots acc terms) := by
  induction terms generalizing acc with
  | nil => exact hacc
  | cons hd tl ih =>
      rcases hd with ⟨j, w⟩
      exact ih (q16MacTieEven acc w (slots ((inBase + j) % 32))) (q16MacTieEven_in_i32 _ _ _)

/-- Exact full-neuron compiler emission (`tempsynth/lowering.py:lower_q16_to_vdna` lines 361-379). -/
def emitNeuron
    (inBase : Nat) (terms : List (Nat × Int)) (bias : Int)
    (act : Q16Activation) (outSlot : Nat) (isLast : Bool) : List VDNAOp :=
  [.imm32 bias] ++
  emitMacTerms inBase terms ++
  emitActivation outSlot act ++
  (if isLast then [.dup, .slotSet outSlot] else [.slotSet outSlot])

/-- Reference Python semantics of one Q16 neuron (`tempsynth/q16.py`). -/
def evalNeuronQ16
    (inBase : Nat) (slots : SlotBank) (terms : List (Nat × Int))
    (bias : Int) (act : Q16Activation) : Int :=
  q16Activate act (foldMacQ16 inBase slots bias terms)

/-- **Theorem 3 (Full Q16 Neuron -> vDNA-Lang Ribosome Soundness):**
    For ANY `Int32` bias, ANY sparse/dense weight list `terms`, ANY activation `act` in
    `{linear, relu, step, hard_tanh, pwl_tanh}`, and ANY slot bank `slots`, executing the emitted
    vDNA-Lang opcodes writes the EXACT Python result `y = evalNeuronQ16 ...` into `slots[outSlot]`
    (and leaves `y` on top of the stack iff `isLast = true`), leaving every other slot untouched. -/
theorem emitNeuron_sound
    (inBase : Nat) (terms : List (Nat × Int)) (bias : Int) (hbias : isInt32 bias)
    (act : Q16Activation) (outSlot : Nat) (isLast : Bool)
    (stk : List Int) (slots : SlotBank) :
    let y := evalNeuronQ16 inBase slots terms bias act
    execProg (emitNeuron inBase terms bias act outSlot isLast) stk slots =
      some (if isLast then y :: stk else stk, updateSlot slots outSlot y) := by
  dsimp only [evalNeuronQ16]
  have hacc : isInt32 (foldMacQ16 inBase slots bias terms) :=
    foldMacQ16_in_i32 inBase slots bias hbias terms
  unfold emitNeuron
  rw [execProg_append, execProg_append, execProg_append]
  simp only [execProg, execOp]
  rw [emitMacTerms_sound inBase terms bias stk slots]
  dsimp only
  rw [emitActivation_sound outSlot act (foldMacQ16 inBase slots bias terms) hacc stk slots]
  dsimp only
  cases act <;> cases isLast <;> simp [execProg, execOp, updateSlot_same]

/-! ## 5. Ping-Pong Multi-Neuron Layer & Arbitrary-Depth Q16Network Soundness -/

/-- A single lowered Q16 neuron specification (supports both dense `Q16Layer` and sparse `Q16SparseLayer`). -/
structure NeuronSpec where
  terms : List (Nat × Int)
  bias : Int
  act : Q16Activation
  deriving Repr

/-- Every weight index `j` stays strictly inside the 16-slot bank `[0..15]`. -/
def termsInBank (terms : List (Nat × Int)) : Prop :=
  ∀ p ∈ terms, p.1 < 16

/-- Bank disjointness for the 32-slot vDNA-Lang ping-pong allocator (`0 ↔ 16`). -/
def disjointBanks (inBase outBase : Nat) : Prop :=
  ∀ j i, j < 16 → i < 16 → (inBase + j) % 32 ≠ (outBase + i) % 32

theorem bank_0_16_disjoint : disjointBanks 0 16 := by
  intro j i hj hi
  omega

theorem bank_16_0_disjoint : disjointBanks 16 0 := by
  intro j i hj hi
  omega

/-- Updating a slot outside the input bank leaves `foldMacQ16` completely invariant. -/
theorem foldMacQ16_update_disjoint
    (inBase outSlot : Nat) (slots : SlotBank) (v acc : Int)
    (terms : List (Nat × Int))
    (hdisj : ∀ p ∈ terms, (inBase + p.1) % 32 ≠ outSlot % 32) :
    foldMacQ16 inBase (updateSlot slots outSlot v) acc terms =
      foldMacQ16 inBase slots acc terms := by
  induction terms generalizing acc with
  | nil => rfl
  | cons hd tl ih =>
      rcases hd with ⟨j, w⟩
      have hne : (inBase + j) % 32 ≠ outSlot % 32 := hdisj (j, w) (List.mem_cons_self ..)
      have htl : ∀ p ∈ tl, (inBase + p.1) % 32 ≠ outSlot % 32 :=
        fun p hp => hdisj p (List.mem_cons_of_mem _ hp)
      simp only [foldMacQ16, updateSlot, hne, ↓reduceIte]
      exact ih (q16MacTieEven acc w (slots ((inBase + j) % 32))) htl

/-- Exact emitted bytecode for a sequence of neurons writing into consecutive slots `outBase + idx`.
    When `isLast = true` (final layer of `tempsynth/lowering.py:lower_q16_to_vdna`), each neuron
    emits `[.dup, .slotSet (outBase + idx)]`, placing outputs BOTH on the stack AND in `output_slots`. -/
def emitNeurons (inBase outBase : Nat) (isLast : Bool) : Nat → List NeuronSpec → List VDNAOp
  | _, [] => []
  | idx, n :: rest =>
      emitNeuron inBase n.terms n.bias n.act (outBase + idx) isLast ++
      emitNeurons inBase outBase isLast (idx + 1) rest

/-- Exact reference slot state produced by evaluating a layer from frozen input `initSlots`. -/
def evalNeuronsSlots (inBase outBase : Nat) (initSlots : SlotBank) :
    Nat → List NeuronSpec → SlotBank → SlotBank
  | _, [], cur => cur
  | idx, n :: rest, cur =>
      let y := evalNeuronQ16 inBase initSlots n.terms n.bias n.act
      evalNeuronsSlots inBase outBase initSlots (idx + 1) rest (updateSlot cur (outBase + idx) y)

/-- Exact reference stack state after evaluating a layer (`isLast = true` pushes each neuron's
    output `y_0, ..., y_{m-1}` onto `stk`, leaving `y_{m-1}` at the top of the stack). -/
def evalNeuronsStack (inBase : Nat) (initSlots : SlotBank) (isLast : Bool) :
    List NeuronSpec → List Int → List Int
  | [], stk => stk
  | n :: rest, stk =>
      let y := evalNeuronQ16 inBase initSlots n.terms n.bias n.act
      evalNeuronsStack inBase initSlots isLast rest (if isLast then y :: stk else stk)

/-- **Theorem 4 (Full Layer Ping-Pong Soundness — Intermediate & Final Layers):**
    Executing `emitNeurons inBase outBase isLast idx neurons` on disjoint ping-pong banks writes
    every neuron's exact reference output `evalNeuronQ16 inBase initSlots` into
    `slots[outBase + idx + k]` without mutating the input bank, AND leaves the exact expected
    stack (`stk` for intermediate layers `isLast = false`, or `y_{m-1} :: ... :: y_0 :: stk` for
    the final layer `isLast = true`). -/
theorem emitNeurons_sound
    (inBase outBase : Nat) (hdisj : disjointBanks inBase outBase)
    (initSlots : SlotBank) (isLast : Bool) :
    ∀ (idx : Nat) (neurons : List NeuronSpec) (stk : List Int) (curSlots : SlotBank),
      (∀ j, j < 16 → curSlots ((inBase + j) % 32) = initSlots ((inBase + j) % 32)) →
      idx + neurons.length ≤ 16 →
      (∀ n ∈ neurons, isInt32 n.bias ∧ termsInBank n.terms) →
      execProg (emitNeurons inBase outBase isLast idx neurons) stk curSlots =
        some (evalNeuronsStack inBase initSlots isLast neurons stk,
              evalNeuronsSlots inBase outBase initSlots idx neurons curSlots) := by
  intro idx neurons
  induction neurons generalizing idx with
  | nil =>
      intro stk curSlots _ _ _
      rfl
  | cons n rest ih =>
      intro stk curSlots hagree hlen hall
      have hn := hall n (List.mem_cons_self ..)
      have hrest : ∀ m ∈ rest, isInt32 m.bias ∧ termsInBank m.terms :=
        fun m hm => hall m (List.mem_cons_of_mem _ hm)
      have hidx_lt : idx < 16 := by simp only [List.length_cons] at hlen; omega
      have hlen' : (idx + 1) + rest.length ≤ 16 := by simp only [List.length_cons] at hlen; omega
      -- First prove evalNeuronQ16 on curSlots equals evalNeuronQ16 on initSlots
      have hfold_eq :
          foldMacQ16 inBase curSlots n.bias n.terms =
          foldMacQ16 inBase initSlots n.bias n.terms := by
        have haux : ∀ (ts : List (Nat × Int)) (acc : Int),
            (∀ p ∈ ts, p.1 < 16) →
            foldMacQ16 inBase curSlots acc ts = foldMacQ16 inBase initSlots acc ts := by
          intro ts
          induction ts with
          | nil => intro acc _; rfl
          | cons hd tl iht =>
              intro acc hts
              rcases hd with ⟨j, w⟩
              have hj : j < 16 := hts (j, w) (List.mem_cons_self ..)
              have htl : ∀ p ∈ tl, p.1 < 16 := fun p hp => hts p (List.mem_cons_of_mem _ hp)
              simp only [foldMacQ16, hagree j hj]
              exact iht _ htl
        exact haux n.terms n.bias hn.2
      have hneuron_eq :
          evalNeuronQ16 inBase curSlots n.terms n.bias n.act =
          evalNeuronQ16 inBase initSlots n.terms n.bias n.act := by
        unfold evalNeuronQ16
        rw [hfold_eq]
      unfold emitNeurons evalNeuronsSlots evalNeuronsStack
      rw [execProg_append]
      have hstep := emitNeuron_sound inBase n.terms n.bias hn.1 n.act (outBase + idx) isLast stk curSlots
      dsimp only at hstep
      rw [hstep, hneuron_eq]
      dsimp only
      -- Input bank agreement still holds after writing to outBase + idx
      have hagree' : ∀ j, j < 16 →
          updateSlot curSlots (outBase + idx) (evalNeuronQ16 inBase initSlots n.terms n.bias n.act)
            ((inBase + j) % 32) = initSlots ((inBase + j) % 32) := by
        intro j hj
        have hne : (inBase + j) % 32 ≠ (outBase + idx) % 32 := hdisj j idx hj hidx_lt
        simp only [updateSlot, hne, ↓reduceIte]
        exact hagree j hj
      exact ih (idx + 1) _ _ hagree' hlen' hrest

/-- Alternating ping-pong bank layout for arbitrary-depth `Q16Network` lowering (`0 ↔ 16`). -/
def pingPongBase (layerIdx : Nat) : Nat :=
  if layerIdx % 2 = 0 then 0 else 16

theorem pingPong_disjoint (layerIdx : Nat) :
    disjointBanks (pingPongBase layerIdx) (pingPongBase (layerIdx + 1)) := by
  unfold pingPongBase
  by_cases h : layerIdx % 2 = 0
  · have h1 : (layerIdx + 1) % 2 ≠ 0 := by omega
    simp only [h, h1, ↓reduceIte]
    exact bank_0_16_disjoint
  · have h1 : (layerIdx + 1) % 2 = 0 := by omega
    simp only [h, h1, ↓reduceIte]
    exact bank_16_0_disjoint

/-- Multi-layer `Q16Network` emission matching `tempsynth/lowering.py:lower_q16_to_vdna` line-for-line:
    intermediate layers emit `isLast = false` (`SLOT_SET` only); the final layer emits `isLast = true`
    (`DUP; SLOT_SET`), leaving outputs both on the ribosome stack and in `output_slots`. -/
def emitNetwork : Nat → List (List NeuronSpec) → List VDNAOp
  | _, [] => []
  | layerIdx, [lastLayer] =>
      emitNeurons (pingPongBase layerIdx) (pingPongBase (layerIdx + 1)) true 0 lastLayer
  | layerIdx, layer :: nextLayer :: rest =>
      emitNeurons (pingPongBase layerIdx) (pingPongBase (layerIdx + 1)) false 0 layer ++
      emitNetwork (layerIdx + 1) (nextLayer :: rest)

/-- Reference multi-layer `Q16Network` slot bank state. -/
def evalNetworkSlots : Nat → List (List NeuronSpec) → SlotBank → SlotBank
  | _, [], slots => slots
  | layerIdx, layer :: rest, slots =>
      let slots' := evalNeuronsSlots (pingPongBase layerIdx) (pingPongBase (layerIdx + 1)) slots 0 layer slots
      evalNetworkSlots (layerIdx + 1) rest slots'

/-- Reference multi-layer `Q16Network` final stack state (final layer outputs pushed onto `stk`). -/
def evalNetworkStack : Nat → List (List NeuronSpec) → List Int → SlotBank → List Int
  | _, [], stk, _ => stk
  | layerIdx, [lastLayer], stk, slots =>
      evalNeuronsStack (pingPongBase layerIdx) slots true lastLayer stk
  | layerIdx, layer :: nextLayer :: rest, stk, slots =>
      let slots' := evalNeuronsSlots (pingPongBase layerIdx) (pingPongBase (layerIdx + 1)) slots 0 layer slots
      evalNetworkStack (layerIdx + 1) (nextLayer :: rest) stk slots'

theorem evalNeuronsStack_false (inBase : Nat) (initSlots : SlotBank) :
    ∀ (neurons : List NeuronSpec) (stk : List Int),
      evalNeuronsStack inBase initSlots false neurons stk = stk
  | [], _ => rfl
  | _ :: rest, stk => evalNeuronsStack_false inBase initSlots rest stk

/-- **Theorem 5 (Arbitrary-Depth `Q16Network` -> vDNA-Lang ISA Equivalence — Slots AND Stack):**
    For EVERY well-typed `Q16Network` (any depth `L`, any width ≤ 16 per layer, any `Int32`
    weights/biases, any mix of `{linear, relu, step, hard_tanh, pwl_tanh}` activations) and EVERY
    input vector loaded in slots `[0..15]`, executing the lowered vDNA-Lang program produces BOTH
    the EXACT bit-identical final slot bank AND the EXACT bit-identical final output stack as
    `tempsynth/q16.py:Q16Network.run_q16` + `tempsynth/lowering.py:lower_q16_to_vdna`. -/
theorem emitNetwork_sound :
    ∀ (layerIdx : Nat) (layers : List (List NeuronSpec)) (stk : List Int) (slots : SlotBank),
      (∀ layer ∈ layers, layer.length ≤ 16 ∧ ∀ n ∈ layer, isInt32 n.bias ∧ termsInBank n.terms) →
      execProg (emitNetwork layerIdx layers) stk slots =
        some (evalNetworkStack layerIdx layers stk slots, evalNetworkSlots layerIdx layers slots) := by
  intro layerIdx layers
  induction layers generalizing layerIdx with
  | nil =>
      intro stk slots _
      rfl
  | cons layer rest ih =>
      intro stk slots hall
      have hlayer := hall layer (List.mem_cons_self ..)
      cases rest with
      | nil =>
          unfold emitNetwork evalNetworkStack evalNetworkSlots
          exact emitNeurons_sound
            (pingPongBase layerIdx) (pingPongBase (layerIdx + 1))
            (pingPong_disjoint layerIdx) slots true 0 layer stk slots
            (fun _ _ => rfl) (by omega) hlayer.2
      | cons nextLayer tail =>
          have hrest : ∀ l ∈ (nextLayer :: tail), l.length ≤ 16 ∧ ∀ n ∈ l, isInt32 n.bias ∧ termsInBank n.terms :=
            fun l hl => hall l (List.mem_cons_of_mem _ hl)
          unfold emitNetwork evalNetworkStack evalNetworkSlots
          rw [execProg_append]
          have hstep := emitNeurons_sound
            (pingPongBase layerIdx) (pingPongBase (layerIdx + 1))
            (pingPong_disjoint layerIdx) slots false 0 layer stk slots
            (fun _ _ => rfl) (by omega) hlayer.2
          rw [hstep, evalNeuronsStack_false]
          exact ih (layerIdx + 1) stk _ hrest

end Q16LoweringSoundness
end VDNA
