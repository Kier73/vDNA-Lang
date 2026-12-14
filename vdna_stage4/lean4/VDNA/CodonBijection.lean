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

end VDNA
