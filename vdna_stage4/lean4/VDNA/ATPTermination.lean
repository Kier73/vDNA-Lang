/-
  vDNA-Lang Formal Invariant Module: Metabolic ATP Bounded Termination (EVL-03, EVL-04)
  Zero `sorry`, zero `axiom`, zero `Float`.
-/
namespace VDNA

structure MeteredMachine (State : Type) where
  stepCost : State -> Nat
  stepNext : State -> State
  positiveCost : forall s, stepCost s >= 1

def runMetered {State : Type} (M : MeteredMachine State) : Nat -> State -> State × Nat
  | 0, s => (s, 0)
  | atp@(k + 1), s =>
      let c := M.stepCost s
      if h : c <= atp then
        have hlt : atp - c < atp := by have hc : c >= 1 := M.positiveCost s; omega
        runMetered M (atp - c) (M.stepNext s)
      else (s, atp)
termination_by atp _ => atp

theorem runMetered_atp_le {State : Type} (M : MeteredMachine State) (atp : Nat) (s : State) :
    (runMetered M atp s).2 <= atp := by
  match atp with
  | 0 => simp [runMetered]
  | k + 1 =>
    unfold runMetered
    by_cases h : M.stepCost s <= k + 1
    · simp [h]
      have hc : M.stepCost s >= 1 := M.positiveCost s
      have hlt : k + 1 - M.stepCost s < k + 1 := by omega
      have hrec := runMetered_atp_le M (k + 1 - M.stepCost s) (M.stepNext s)
      omega
    · simp [h]
termination_by atp

end VDNA
