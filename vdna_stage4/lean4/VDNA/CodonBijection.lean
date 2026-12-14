/-
  vDNA-Lang Formal Invariant Module: Syntactic & Framing Bijection (SYN-01, SYN-03)
  Aligned with VL-Math Lean 4 formal authority. Zero `sorry`, zero `axiom`, zero `Float`.
-/
namespace VDNA

inductive Base : Type where
  | A | C | G | T
  deriving DecidableEq, Repr

def Base.comp : Base -> Base
  | .A => .T | .C => .G | .G => .C | .T => .A

theorem Base.comp_involutive (b : Base) : b.comp.comp = b := by
  cases b <;> rfl

def Base.toFin4 : Base -> Fin 4
  | .A => ⟨0, by decide⟩ | .C => ⟨1, by decide⟩ | .G => ⟨2, by decide⟩ | .T => ⟨3, by decide⟩

def Base.ofFin4 : Fin 4 -> Base
  | ⟨0, _⟩ => .A | ⟨1, _⟩ => .C | ⟨2, _⟩ => .G | ⟨3, _⟩ => .T

theorem Base.ofFin4_toFin4 (b : Base) : Base.ofFin4 (Base.toFin4 b) = b := by
  cases b <;> rfl

theorem Base.toFin4_ofFin4 (x : Fin 4) : Base.toFin4 (Base.ofFin4 x) = x := by
  match x with
  | ⟨0, _⟩ | ⟨1, _⟩ | ⟨2, _⟩ | ⟨3, _⟩ => rfl

structure QuadCodon where
  b3 : Base
  b2 : Base
  b1 : Base
  b0 : Base
  deriving DecidableEq, Repr

def QuadCodon.comp (q : QuadCodon) : QuadCodon := ⟨q.b3.comp, q.b2.comp, q.b1.comp, q.b0.comp⟩
def QuadCodon.revComp (q : QuadCodon) : QuadCodon := ⟨q.b0.comp, q.b1.comp, q.b2.comp, q.b3.comp⟩

theorem QuadCodon.comp_involutive (q : QuadCodon) : q.comp.comp = q := by
  cases q with | mk b3 b2 b1 b0 => simp [QuadCodon.comp, Base.comp_involutive]

theorem QuadCodon.revComp_involutive (q : QuadCodon) : q.revComp.revComp = q := by
  cases q with | mk b3 b2 b1 b0 => simp [QuadCodon.revComp, Base.comp_involutive]

/- Canonical JS/JSON-Safe 64-bit Integer Folding Bijection (hi32, lo32 < 2^32 < 2^53) -/
def U32_MOD : Nat := 4294967296
def U64_MOD : Nat := 18446744073709551616
def JS_SAFE_BOUND : Nat := 9007199254740992

structure Fold64 where
  hi32 : Nat
  lo32 : Nat
  hi_lt : hi32 < U32_MOD
  lo_lt : lo32 < U32_MOD
  deriving DecidableEq, Repr

def foldU64 (x : Nat) (hx : x < U64_MOD) : Fold64 :=
  ⟨x / U32_MOD, x % U32_MOD, by unfold U32_MOD U64_MOD at *; omega, by unfold U32_MOD; omega⟩

def unfoldU64 (f : Fold64) : Nat :=
  f.hi32 * U32_MOD + f.lo32

theorem unfoldU64_foldU64 (x : Nat) (hx : x < U64_MOD) :
    unfoldU64 (foldU64 x hx) = x := by
  simp only [unfoldU64, foldU64, U32_MOD]
  omega

theorem unfoldU64_lt (f : Fold64) : unfoldU64 f < U64_MOD := by
  have hh := f.hi_lt
  have hl := f.lo_lt
  unfold unfoldU64 U32_MOD U64_MOD at *
  omega

theorem foldU64_unfoldU64 (f : Fold64) :
    foldU64 (unfoldU64 f) (unfoldU64_lt f) = f := by
  cases f with
  | mk hi lo hhi hlo =>
    simp only [foldU64, unfoldU64, Fold64.mk.injEq]
    unfold U32_MOD at *
    constructor <;> omega

theorem fold64_limbs_js_safe (f : Fold64) :
    f.hi32 < JS_SAFE_BOUND ∧ f.lo32 < JS_SAFE_BOUND := by
  have hh := f.hi_lt
  have hl := f.lo_lt
  unfold U32_MOD JS_SAFE_BOUND at *
  omega

end VDNA
