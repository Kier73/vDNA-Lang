/-
  vDNA-Lang Formal Invariant Module: Exact Non-Abelian Group Feistel Bijectivity (EVL-01, Comb. 7)
  Zero `sorry`, zero `axiom`, zero `Float`.
-/
namespace VDNA

structure ExactGroup (G : Type) where
  one : G
  mul : G -> G -> G
  inv : G -> G
  mul_assoc : forall a b c, mul (mul a b) c = mul a (mul b c)
  mul_one : forall a, mul a one = a
  one_mul : forall a, mul one a = a
  mul_inv_right : forall a, mul a (inv a) = one
  inv_mul_left : forall a, mul (inv a) a = one

def feistelFwd {G K : Type} (grp : ExactGroup G) (F : G -> K -> G) (k : K) (st : G × G) : G × G :=
  (st.2, grp.mul st.1 (F st.2 k))

def feistelRev {G K : Type} (grp : ExactGroup G) (F : G -> K -> G) (k : K) (st : G × G) : G × G :=
  (grp.mul st.2 (grp.inv (F st.1 k)), st.1)

theorem feistel_rev_fwd {G K : Type} (grp : ExactGroup G) (F : G -> K -> G) (k : K) (st : G × G) :
    feistelRev grp F k (feistelFwd grp F k st) = st := by
  cases st with | mk L R => simp [feistelFwd, feistelRev, grp.mul_assoc, grp.mul_inv_right, grp.mul_one]

theorem feistel_fwd_rev {G K : Type} (grp : ExactGroup G) (F : G -> K -> G) (k : K) (st : G × G) :
    feistelFwd grp F k (feistelRev grp F k st) = st := by
  cases st with | mk L R => simp [feistelFwd, feistelRev, grp.mul_assoc, grp.inv_mul_left, grp.mul_one]

def runFeistelFwd {G K : Type} (grp : ExactGroup G) (F : G -> K -> G) : List K -> G × G -> G × G
  | [], st => st | k :: ks, st => runFeistelFwd grp F ks (feistelFwd grp F k st)

def runFeistelRev {G K : Type} (grp : ExactGroup G) (F : G -> K -> G) : List K -> G × G -> G × G
  | [], st => st | k :: ks, st => runFeistelRev grp F ks (feistelRev grp F k st)

theorem runFeistel_append {G K : Type} (grp : ExactGroup G) (F : G -> K -> G)
    (ks1 ks2 : List K) (st : G × G) :
    runFeistelRev grp F (ks1 ++ ks2) st = runFeistelRev grp F ks2 (runFeistelRev grp F ks1 st) := by
  induction ks1 generalizing st with
  | nil => rfl | cons k ks ih => simp [runFeistelRev, ih]

theorem feistel_trace_uncompute {G K : Type} (grp : ExactGroup G) (F : G -> K -> G)
    (keys : List K) (st : G × G) :
    runFeistelRev grp F keys.reverse (runFeistelFwd grp F keys st) = st := by
  induction keys generalizing st with
  | nil => rfl
  | cons k ks ih => simp [runFeistelFwd, List.reverse_cons, runFeistel_append, ih, runFeistelRev, feistel_rev_fwd]

end VDNA
