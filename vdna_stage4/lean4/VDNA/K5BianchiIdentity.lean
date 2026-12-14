/-
  vDNA-Lang Formal Invariant Module: Discrete Non-Abelian Bianchi Identity & 1-Shot Nilpotent Surgery (SAVCE T-27, T-29)
  Zero `sorry`, zero `axiom`, zero `Float`.
-/
import VDNA.MembraneSheafIsolation

namespace VDNA

private theorem mul_inv_cancel_right {G : Type} (grp : ExactGroup G) (a b : G) :
    grp.mul (grp.mul a b) (grp.inv b) = a := by
  rw [grp.mul_assoc, grp.mul_inv_right, grp.mul_one]

private theorem inv_mul_cancel_left {G : Type} (grp : ExactGroup G) (a b : G) :
    grp.mul (grp.inv a) (grp.mul a b) = b := by
  rw [<- grp.mul_assoc, grp.inv_mul_left, grp.one_mul]

theorem one_shot_detour_heal {G : Type} (grp : ExactGroup G) (u_uv u_uw u_wv : G)
    (hflat : grp.mul (grp.inv u_uv) (grp.mul u_wv u_uw) = grp.one) :
    u_uv = grp.mul u_wv u_uw := by
  have h1 : grp.mul u_uv (grp.mul (grp.inv u_uv) (grp.mul u_wv u_uw)) = grp.mul u_uv grp.one := by rw [hflat]
  rw [<- grp.mul_assoc, grp.mul_inv_right, grp.one_mul, grp.mul_one] at h1
  exact h1.symm

theorem discrete_nonabelian_bianchi {G : Type} (grp : ExactGroup G)
    (u_ab u_ac u_ad u_bc u_bd u_cd : G) :
    let W_abc := grp.mul (grp.inv u_ac) (grp.mul u_bc u_ab)
    let W_acd := grp.mul (grp.inv u_ad) (grp.mul u_cd u_ac)
    let W_abd := grp.mul (grp.inv u_ad) (grp.mul u_bd u_ab)
    let W_bcd := grp.mul (grp.inv u_bd) (grp.mul u_cd u_bc)
    let conj_bcd := grp.mul (grp.inv u_ab) (grp.mul W_bcd u_ab)
    grp.mul W_abd conj_bcd = grp.mul W_acd W_abc := by
  intro W_abc W_acd W_abd W_bcd conj_bcd
  have hL : grp.mul W_abd conj_bcd = grp.mul (grp.inv u_ad) (grp.mul u_cd (grp.mul u_bc u_ab)) := by
    dsimp only [W_abd, conj_bcd, W_bcd]
    rw [grp.mul_assoc (grp.inv u_ad) (grp.mul u_bd u_ab)]
    rw [<- grp.mul_assoc (grp.mul u_bd u_ab) (grp.inv u_ab), mul_inv_cancel_right grp u_bd u_ab]
    rw [grp.mul_assoc (grp.inv u_bd) (grp.mul u_cd u_bc) u_ab]
    rw [<- grp.mul_assoc u_bd (grp.inv u_bd), grp.mul_inv_right, grp.one_mul, grp.mul_assoc u_cd u_bc u_ab]
  have hR : grp.mul W_acd W_abc = grp.mul (grp.inv u_ad) (grp.mul u_cd (grp.mul u_bc u_ab)) := by
    dsimp only [W_acd, W_abc]
    rw [grp.mul_assoc (grp.inv u_ad) (grp.mul u_cd u_ac), grp.mul_assoc u_cd u_ac]
    rw [<- grp.mul_assoc u_ac (grp.inv u_ac), grp.mul_inv_right, grp.one_mul]
  rw [hL, hR]

end VDNA
