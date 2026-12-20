/-
Level slack of an AIG node is never negative
============================================

A Lean 4 proof (core Lean only, no Mathlib) of the invariant behind ABC's level-based
required-time bookkeeping:

    slack(v) = ReqLevel(v) - Level(v) = (LevelMax + 1 - LevelR(v)) - Level(v) >= 0.

The model mirrors the C code.  Line numbers refer to this checkout.

  Level(v)      Abc_ObjLevelNew            src/base/abci/abcTiming.c:1264
                = max over the fanins + (fanin number > 0)   (max over an empty list = 0);
                evaluated for every node by Abc_NtkLevel (src/base/abc/abcDfs.c:1545, :1443)
  LevelMax      Abc_NtkStartReverseLevels  src/base/abci/abcTiming.c:1374
                = Abc_NtkLevel(pNtk) + nMaxLevelIncrease
  LevelR(v)     Abc_ObjReverseLevelNew     src/base/abci/abcTiming.c:1284
                = 1 + max over the fanouts   (abcTiming.c:1379-1381, reverse DFS order)
                COs are not visited (Abc_NtkDfsReverse_rec returns early, abcDfs.c:294), so they
                keep the fill value 0 (abcTiming.c:1377); so does any object outside the DFS list.
  ReqLevel(v)   Abc_ObjRequiredLevel        src/base/abci/abcTiming.c:1308
                = LevelMax + 1 - LevelR(v)
  slack(v)      Abc_ObjRequiredLevel(pNode) - pNode->Level
                                            src/base/abci/abcRmInverters.c:543, :569, :602
                (consumer: Abc_NtkRmInverter, gain-based inverter removal on a strashed AIG)

`src/aig/aig/aigTiming.c` (Aig_Man_t) is the same construction: Aig_ObjReverseLevelNew :117,
Aig_ObjRequiredLevel :100 (`nLevelMax + 1 - reverse level`); POs are pre-marked in
Aig_ManDfsReverse (src/aig/aig/aigDfs.c:479-480) and therefore stay at reverse level 0.

How to read the model.  `Net` takes the arrival and reverse level functions as data together
with the two recurrences above.  ABC's loops evaluate exactly these recurrences, so the arrays
produced by the code are one instance of `Net`; every theorem below holds for every instance.
No acyclicity is needed: the inequality follows from the recurrences alone.

The last section instantiates the definitions on a hand-computed circuit and checks the
numbers that the C harness in this directory prints for the same circuit.  Walkthrough: levslack/LevelSlack.md.

Check:  lean levslack/LevelSlack.lean      (tested with Lean 4.25.1 and 4.34.0)
-/

set_option autoImplicit false

/-- Objects of a logic network, by ABC object type. -/
inductive Kind where
  | ci   : Kind   -- combinational input  (ABC_OBJ_PI / ABC_OBJ_BO)
  | node : Kind   -- logic node           (ABC_OBJ_NODE)
  | co   : Kind   -- combinational output (ABC_OBJ_PO / ABC_OBJ_BI)
  deriving DecidableEq

namespace LevelSlack

variable {V : Type}

/-! ## The `Level = Abc_MaxInt(Level, ...)` loop as a function on lists -/

/-- Largest `g u` over `u ∈ l`, and 0 when `l` is empty. -/
def lmax (g : V → Nat) (l : List V) : Nat :=
  l.foldr (fun u acc => max (g u) acc) 0

theorem le_lmax {g : V → Nat} {l : List V} {u : V} (h : u ∈ l) : g u ≤ lmax g l := by
  induction l with
  | nil => simp at h
  | cons a l ih =>
    rcases List.mem_cons.mp h with rfl | h'
    · change g u ≤ max (g u) (lmax g l)
      exact Nat.le_max_left _ _
    · change g u ≤ max (g a) (lmax g l)
      exact Nat.le_trans (ih h') (Nat.le_max_right _ _)

theorem lmax_le {g : V → Nat} {l : List V} {b : Nat} (h : ∀ u ∈ l, g u ≤ b) : lmax g l ≤ b := by
  induction l with
  | nil => simp [lmax]
  | cons a l ih =>
    change max (g a) (lmax g l) ≤ b
    have h1 := h a (List.Mem.head _)
    have h2 := ih fun u hu => h u (List.Mem.tail _ hu)
    omega

/-- `Abc_ObjLevelNew` adds 1 only when the fanin list is non-empty (abcTiming.c:1270). -/
theorem cond_mem {l : List V} {u : V} (h : u ∈ l) : cond l.isEmpty 0 1 = 1 := by
  cases l with
  | nil => simp at h
  | cons a l => rfl

/-- Additive form of `lmax_le`: a common offset `c` can be pulled out of the bound. -/
theorem lmax_add_le {g : V → Nat} {l : List V} {b c : Nat} (hc : c ≤ b)
    (h : ∀ u ∈ l, c + g u ≤ b) : c + lmax g l ≤ b :=
  Nat.le_trans (Nat.add_le_add_left (lmax_le (b := b - c) fun u hu => by
    have := h u hu
    omega) c) (by omega)

/-! ## The abcTiming.c model -/

/-- A logic network with ABC's arrival levels `L` and reverse levels `R`. -/
structure Net (V : Type) where
  kind : V → Kind
  fanins : V → List V      -- Abc_ObjForEachFanin  (abcTiming.c:1268)
  fanouts : V → List V     -- Abc_ObjForEachFanout (abcTiming.c:1288)
  fanouts_ok : ∀ v u, u ∈ fanouts v ↔ v ∈ fanins u
  ci_noFanins : ∀ v, kind v = Kind.ci → fanins v = []
  -- arrival level, Abc_ObjLevelNew (abcTiming.c:1264-1271)
  L : V → Nat
  L_node : ∀ v, kind v = Kind.node → L v = lmax L (fanins v) + cond (fanins v).isEmpty 0 1
  -- reverse level, Abc_ObjReverseLevelNew (abcTiming.c:1284-1294): 1 + max over the fanouts
  -- for visited nodes; 0 for COs and for objects that were never visited (fill value)
  R : V → Nat
  R_co : ∀ v, kind v = Kind.co → R v = 0
  R_node : ∀ v, kind v = Kind.node → R v = 0 ∨ R v = 1 + lmax R (fanouts v)

/-- A fanout of a node is a logic node or a CO; a CI is never a fanout (it has no fanins). -/
theorem fanout_kind (N : Net V) {v u : V} (h : u ∈ N.fanouts v) :
    N.kind u = Kind.node ∨ N.kind u = Kind.co := by
  have hvi : v ∈ N.fanins u := (N.fanouts_ok v u).mp h
  rcases hk : N.kind u with _ | _ | _
  · rw [N.ci_noFanins u hk] at hvi; simp at hvi
  · exact Or.inl rfl
  · exact Or.inr rfl

/-- A logic node sits one level above each of its fanins. -/
theorem fanin_level_le (N : Net V) {v u : V} (h : v ∈ N.fanins u)
    (hu : N.kind u = Kind.node) : N.L v + 1 ≤ N.L u := by
  have hLu := N.L_node u hu
  rw [cond_mem h] at hLu
  have := le_lmax (g := N.L) h
  omega

/-- **Core invariant.**  For every logic node, arrival level + reverse level is at most
`M + 1`, for any `M` that bounds the node levels.  With `M = LevelMax` this is exactly
`LevelMax + 1 - LevelR(v) ≥ Level(v)`: the required level is at least the arrival level.

Proof: strong induction on `R v`.  If `R v = 1 + max over the fanouts`, bound each fanout `u`:
a CO contributes 0; a logic fanout `u` has `L u ≥ L v + 1` and `R u < R v`, so by induction
`L u + R u ≤ M + 1` yields `R u ≤ M - L v`.  Taking the maximum and adding 1 closes it. -/
theorem L_add_R_le (N : Net V) {M : Nat} (hM : ∀ v, N.kind v = Kind.node → N.L v ≤ M) :
    ∀ (n : Nat) (v : V), N.kind v = Kind.node → N.R v ≤ n → N.L v + N.R v ≤ M + 1 := by
  intro n
  induction n with
  | zero =>
    intro v hv hR
    have := hM v hv
    omega
  | succ n ih =>
    intro v hv hR
    have hLv := hM v hv
    rcases N.R_node v hv with h | h
    · omega
    · -- every fanout's reverse level is bounded by M - L v
      have hf : ∀ u ∈ N.fanouts v, N.R u ≤ M - N.L v := by
        intro u hu
        have hvi : v ∈ N.fanins u := (N.fanouts_ok v u).mp hu
        have huR := le_lmax (g := N.R) hu
        rcases fanout_kind N hu with hu' | hu'
        · have h1 := fanin_level_le N hvi hu'
          have h2 := ih u hu' (by omega)
          omega
        · rw [N.R_co u hu']
          omega
      have := lmax_le hf
      rw [h]
      omega

/-- Required level (Abc_ObjRequiredLevel, abcTiming.c:1308), as an integer. -/
def reqLevel (N : Net V) (M : Nat) (v : V) : Int := (M + 1) - N.R v

/-- Level slack (abcRmInverters.c:543): required level minus arrival level. -/
def slack (N : Net V) (M : Nat) (v : V) : Int := reqLevel N M v - N.L v

/-- **Level slack is never negative.**  For any bound `M` on the node levels.  In ABC
`M = pNtk->LevelMax = Abc_NtkLevel(pNtk) + nMaxLevelIncrease`, so in fact
`slack ≥ nMaxLevelIncrease ≥ 0`. -/
theorem slack_nonneg (N : Net V) {M : Nat} (hM : ∀ v, N.kind v = Kind.node → N.L v ≤ M)
    {v : V} (hv : N.kind v = Kind.node) : 0 ≤ slack N M v := by
  unfold slack reqLevel
  have := L_add_R_le N hM (N.R v) v hv (Nat.le_refl _)
  omega

/-- The same statement without subtraction: required level ≥ arrival level. -/
theorem le_reqLevel (N : Net V) {M : Nat} (hM : ∀ v, N.kind v = Kind.node → N.L v ≤ M)
    {v : V} (hv : N.kind v = Kind.node) : N.L v ≤ M + 1 - N.R v := by
  have := L_add_R_le N hM (N.R v) v hv (Nat.le_refl _)
  omega

/-- **The bound is tight.**  A node at the maximum level has no logic fanout (that fanout
would have level `M + 1`), so its reverse level is 1 and its slack is exactly 0: this is the
critical driver of a PO.  Hence "slack ≥ 0" cannot be strengthened to "slack ≥ 1". -/
theorem slack_eq_zero_at_top (N : Net V) {M : Nat} (hM : ∀ v, N.kind v = Kind.node → N.L v ≤ M)
    {v : V} (_hv : N.kind v = Kind.node) (hLv : N.L v = M)
    (hRv : N.R v = 1 + lmax N.R (N.fanouts v)) : N.R v = 1 ∧ slack N M v = 0 := by
  have h0 : lmax N.R (N.fanouts v) = 0 :=
    Nat.eq_zero_of_le_zero (lmax_le fun u hu => by
      have hvi : v ∈ N.fanins u := (N.fanouts_ok v u).mp hu
      rcases fanout_kind N hu with hu' | hu'
      · have := fanin_level_le N hvi hu'
        have := hM u hu'
        omega
      · rw [N.R_co u hu']
        exact Nat.zero_le _)
  rw [h0] at hRv
  exact ⟨by omega, by unfold slack reqLevel; omega⟩

/-! ## The GIA convention -/

/-- GIA (`src/aig/gia/giaUtil.c`) uses a shifted convention: Gia_ManReverseLevel (:653)
propagates only through AND nodes and a node driving only COs has reverse level 0;
Gia_ManComputeSlacks (:721) returns `nLevels - Level - ReverseLevel`. -/
structure GiaNet (V : Type) extends Net V where
  andFanouts : V → List V
  andFanouts_ok : ∀ v u, u ∈ andFanouts v ↔ (u ∈ fanouts v ∧ kind u = Kind.node)
  Rg : V → Nat
  Rg_co : ∀ v, kind v = Kind.co → Rg v = 0
  Rg_node : ∀ v, kind v ≠ Kind.co → Rg v = lmax (fun u => Rg u + 1) (andFanouts v)

/-- GIA invariant: arrival level + GIA reverse level ≤ `N`, for any `N` bounding all levels
(`nLevels` in Gia_ManComputeSlacks). -/
theorem L_add_Rg_le (G : GiaNet V) {N : Nat} (hN : ∀ v, G.L v ≤ N) :
    ∀ (n : Nat) (v : V), G.kind v ≠ Kind.co → G.Rg v ≤ n → G.L v + G.Rg v ≤ N := by
  intro n
  induction n with
  | zero =>
    intro v _ hR
    have := hN v
    omega
  | succ n ih =>
    intro v hv hR
    have h := G.Rg_node v hv
    have hf : ∀ u ∈ G.andFanouts v, G.L v + (G.Rg u + 1) ≤ N := by
      intro u hu
      have ⟨hu', hu''⟩ := (G.andFanouts_ok v u).mp hu
      have hvi : v ∈ G.fanins u := (G.fanouts_ok v u).mp hu'
      have huR := le_lmax (g := fun u => G.Rg u + 1) hu
      change G.Rg u + 1 ≤ lmax (fun u => G.Rg u + 1) (G.andFanouts v) at huR
      have h1 := fanin_level_le G.toNet hvi hu''
      have h2 := ih u (by rw [hu'']; simp) (by omega)
      omega
    have := lmax_add_le (g := fun u => G.Rg u + 1) (hN v) hf
    omega

/-- GIA slacks (`nLevels - L - R`, giaUtil.c:728) are never negative either, for every object. -/
theorem gia_slack_nonneg (G : GiaNet V) {N : Nat} (hN : ∀ v, G.L v ≤ N) (v : V) :
    0 ≤ (N : Int) - G.L v - G.Rg v := by
  by_cases hco : G.kind v = Kind.co
  · rw [G.Rg_co v hco]
    have := hN v
    omega
  · have := L_add_Rg_le G hN (G.Rg v) v hco (Nat.le_refl _)
    omega

/-! ## A hand-computed circuit -/

/-- Objects of the example (the C harness's `mre_typical.aig`). -/
inductive Obj where
  | a | b | c | d                    -- PIs
  | x | y | x2 | y2 | z | w          -- x = a&b, y = c&d, x2 = x&c, y2 = y&d, z = x2&y2, w = y&a
  | oz | ow                          -- POs oz = z, ow = w
  deriving DecidableEq, Repr

namespace Mre

def kind : Obj → Kind
  | .a | .b | .c | .d => .ci
  | .x | .y | .x2 | .y2 | .z | .w => .node
  | .oz | .ow => .co

def fanins : Obj → List Obj
  | .x => [.a, .b]
  | .y => [.c, .d]
  | .x2 => [.x, .c]
  | .y2 => [.y, .d]
  | .z => [.x2, .y2]
  | .w => [.y, .a]
  | .oz => [.z]
  | .ow => [.w]
  | _ => []

def fanouts : Obj → List Obj
  | .a => [.x, .w]
  | .b => [.x]
  | .c => [.y, .x2]
  | .d => [.y, .y2]
  | .x => [.x2]
  | .y => [.y2, .w]
  | .x2 | .y2 => [.z]
  | .z => [.oz]
  | .w => [.ow]
  | _ => []

/-- Arrival levels; `Abc_NtkLevel` does not maintain PO levels, so they are 0 here. -/
def L : Obj → Nat
  | .a | .b | .c | .d => 0
  | .x | .y => 1
  | .x2 | .y2 => 2
  | .z => 3
  | .w => 2
  | _ => 0

/-- Reverse levels; PIs are never visited by Abc_NtkDfsReverse and POs are skipped. -/
def R : Obj → Nat
  | .x | .y => 3
  | .x2 | .y2 => 2
  | .z | .w => 1
  | _ => 0

/-- The example is an instance of the model: its `L` and `R` satisfy the recurrences. -/
def net : Net Obj where
  kind := kind
  fanins := fanins
  fanouts := fanouts
  fanouts_ok := by intro v u; cases v <;> cases u <;> simp [fanouts, fanins]
  ci_noFanins := by intro v h; cases v <;> simp [kind, fanins] at *
  L := L
  L_node := by intro v h; cases v <;> simp [kind, fanins, L, lmax] at *
  R := R
  R_co := by intro v h; cases v <;> simp [kind, R] at *
  R_node := by intro v h; cases v <;> simp [kind, fanouts, R, lmax] at *

theorem levelMax : ∀ v, kind v = Kind.node → L v ≤ 3 := by
  intro v h
  cases v <;> simp [kind, L] at *

/-- Slacks of the six nodes `x y x2 y2 z w`: the critical path has slack 0, the off-critical
node `w` has slack 1.  Same numbers as `/tmp/harness -t /tmp/levslack_aig/mre_typical.aig`. -/
example : [Obj.x, Obj.y, Obj.x2, Obj.y2, Obj.z, Obj.w].map (slack net 3) = [0, 0, 0, 0, 0, 1] := by
  decide

/-- (boundary) the top node of the critical path has slack exactly 0. -/
example : slack net 3 Obj.z = 0 ∧ net.R Obj.z = 1 := by
  have := slack_eq_zero_at_top net levelMax (v := Obj.z) rfl rfl (by decide)
  exact ⟨this.2, this.1⟩

/-- (negative) GIA's formula `nLevels - L - R` with Abc_Ntk's reverse levels is *not* the
Abc_Ntk slack: it would give -1 on the top node.  The `+ 1` of `LevelMax + 1 - R` is essential. -/
example : (3 : Int) - R Obj.z - L Obj.z = -1 := by decide

/-- (negative) counting a PO as reverse level 1 instead of 0 would also give -1. -/
example : (3 : Int) + 1 - 2 - L Obj.z = -1 := by decide

/-- The same circuit under the GIA convention: `Rg v = R v - 1` for the nodes, POs carry the
level of their driver (Gia_ObjSetCoLevel), so GIA slacks `nLevels - L - R` coincide with the
Abc_Ntk slacks above (`harness -t` prints `[GIA]` rows for the same circuit). -/
def Lg : Obj → Nat
  | .x | .y => 1
  | .x2 | .y2 => 2
  | .z | .oz => 3
  | .w | .ow => 2
  | _ => 0

def Rg : Obj → Nat
  | .a | .b | .c | .d => 3
  | .x | .y => 2
  | .x2 | .y2 => 1
  | _ => 0

def andFanouts : Obj → List Obj
  | .a => [.x, .w]
  | .b => [.x]
  | .c => [.y, .x2]
  | .d => [.y, .y2]
  | .x => [.x2]
  | .y => [.y2, .w]
  | .x2 | .y2 => [.z]
  | _ => []

def gia : GiaNet Obj where
  kind := kind
  fanins := fanins
  fanouts := fanouts
  fanouts_ok := by intro v u; cases v <;> cases u <;> simp [fanouts, fanins]
  ci_noFanins := by intro v h; cases v <;> simp [kind, fanins] at *
  L := Lg
  L_node := by intro v h; cases v <;> simp [kind, fanins, Lg, lmax] at *
  R := R
  R_co := by intro v h; cases v <;> simp [kind, R] at *
  R_node := by intro v h; cases v <;> simp [kind, fanouts, R, lmax] at *
  andFanouts := andFanouts
  andFanouts_ok := by intro v u; cases v <;> cases u <;> simp [andFanouts, fanouts, kind]
  Rg := Rg
  Rg_co := by intro v h; cases v <;> simp [kind, Rg] at *
  Rg_node := by intro v h; cases v <;> simp [kind, andFanouts, Rg, lmax] at *

theorem nLevels : ∀ v, Lg v ≤ 3 := by
  intro v
  cases v <;> simp [Lg]

/-- GIA slacks `nLevels - L - R` of `x y x2 y2 z w`, of the PI `a`, and of the PO `oz`. -/
example : [Obj.x, Obj.y, Obj.x2, Obj.y2, Obj.z, Obj.w, Obj.a, Obj.oz].map
    (fun v => (3 : Int) - Lg v - Rg v) = [0, 0, 0, 0, 0, 1, 0, 0] := by decide

end Mre

end LevelSlack

#print axioms LevelSlack.slack_nonneg
#print axioms LevelSlack.le_reqLevel
#print axioms LevelSlack.slack_eq_zero_at_top
#print axioms LevelSlack.L_add_Rg_le
#print axioms LevelSlack.gia_slack_nonneg
