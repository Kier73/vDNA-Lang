/-
  vDNA-Lang Formal Invariant Module: 5-Adic Ultrametric Divisibility & Bruhat-Tits Branch Disjointness (SAVCE Comb. 1)
  Zero `sorry`, zero `axiom`, zero `Float`.
-/
namespace VDNA

theorem dvd_five_pow_add (k : Nat) (x y : Int)
    (hx : ((5 : Int) ^ k) ∣ x) (hy : ((5 : Int) ^ k) ∣ y) :
    ((5 : Int) ^ k) ∣ (x + y) := by
  rcases hx with ⟨a, rfl⟩; rcases hy with ⟨b, rfl⟩; refine ⟨a + b, ?_⟩; rw [Int.mul_add]

theorem dvd_five_pow_sub (k : Nat) (x y : Int)
    (hx : ((5 : Int) ^ k) ∣ x) (hy : ((5 : Int) ^ k) ∣ y) :
    ((5 : Int) ^ k) ∣ (x - y) := by
  rcases hx with ⟨a, rfl⟩; rcases hy with ⟨b, rfl⟩; refine ⟨a - b, ?_⟩; rw [Int.mul_sub]

theorem bruhat_tits_branch_unique (q a1 a2 : Int)
    (h1 : (25 : Int) ∣ (q - a1)) (h2 : (25 : Int) ∣ (q - a2)) :
    (25 : Int) ∣ (a2 - a1) := by
  rcases h1 with ⟨k1, hk1⟩; rcases h2 with ⟨k2, hk2⟩; refine ⟨k1 - k2, ?_⟩; omega

end VDNA
