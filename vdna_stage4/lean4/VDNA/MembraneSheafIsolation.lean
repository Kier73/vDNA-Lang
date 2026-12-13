/-
  vDNA-Lang Formal Invariant Module: Non-Abelian Wilson-Loop Gauge Invariance (NSB-05, T-22, T-27)
  Zero `sorry`, zero `axiom`, zero `Float`.
-/
import VDNA.Feistel2IUncomputation

namespace VDNA

def wilsonLoop {G : Type} (grp : ExactGroup G) (uv vw wu : G) : G :=
  grp.mul wu (grp.mul vw uv)

def gaugeEdge {G : Type} (grp : ExactGroup G) (gu gv e : G) : G :=
  grp.mul (grp.mul gv e) (grp.inv gu)

private theorem cancel_mid {G : Type} (grp : ExactGroup G) (x y z : G) :
    grp.mul (grp.mul x (grp.inv y)) (grp.mul y z) = grp.mul x z := by
  rw [grp.mul_assoc, <- grp.mul_assoc (grp.inv y) y z, grp.inv_mul_left, grp.one_mul]

theorem wilsonLoop_gauge_covariant {G : Type} (grp : ExactGroup G)
    (gu gv gw uv vw wu : G) :
    wilsonLoop grp (gaugeEdge grp gu gv uv) (gaugeEdge grp gv gw vw) (gaugeEdge grp gw gu wu)
    = grp.mul (grp.mul gu (wilsonLoop grp uv vw wu)) (grp.inv gu) := by
  unfold wilsonLoop gaugeEdge
  have h_inner :
      grp.mul (grp.mul (grp.mul gw vw) (grp.inv gv)) (grp.mul (grp.mul gv uv) (grp.inv gu))
      = grp.mul (grp.mul gw vw) (grp.mul uv (grp.inv gu)) := by
    rw [grp.mul_assoc (grp.mul gv uv), <- grp.mul_assoc (grp.inv gv) (grp.mul gv uv)]
    rw [<- grp.mul_assoc (grp.inv gv) gv uv, grp.inv_mul_left, grp.one_mul, grp.mul_assoc]
  rw [h_inner, grp.mul_assoc gw vw (grp.mul uv (grp.inv gu))]
  rw [cancel_mid grp (grp.mul gu wu) gw (grp.mul vw (grp.mul uv (grp.inv gu)))]
  simp only [grp.mul_assoc]

theorem flat_preserved_under_gauge {G : Type} (grp : ExactGroup G)
    (gu gv gw uv vw wu : G) (hflat : wilsonLoop grp uv vw wu = grp.one) :
    wilsonLoop grp (gaugeEdge grp gu gv uv) (gaugeEdge grp gv gw vw) (gaugeEdge grp gw gu wu) = grp.one := by
  rw [wilsonLoop_gauge_covariant, hflat, grp.mul_one, grp.mul_inv_right]

end VDNA
