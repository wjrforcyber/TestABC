# Level slack is never negative: the proof, step by step

Companion to `LevelSlack.lean`. The document has two parts:

- **Part A** explains the proof in plain language, without Lean.
- **Part B** repeats the proof in the terms of the Lean file, with the line that carries each step.

**Claim.** For every logic node `v` of a network whose node levels are bounded by `M`
(in ABC, `M = LevelMax`):

```
slack(v) = reqLevel(v) - L(v) = (M + 1 - R(v)) - L(v) ≥ 0
```

The bound is tight: the driver of a critical PO has slack exactly 0.

Check the proof (bare `lean` hangs on this machine; call the installed toolchain):

```
~/.elan/toolchains/leanprover--lean4---v4.34.0/bin/lean levslack/LevelSlack.lean
```

Expected output: five lines `'LevelSlack.<theorem>' depends on axioms: [propext, Quot.sound]`
and nothing else.

## Part A — The proof in natural language

### A.1 The quantities, in words

- **Arrival level `L(v)`**: how many node levels it takes to reach `v` from an input. A node
  with fanins sits one level above its highest fanin, so `L(v)` is 1 plus the largest level
  among the fanins. Inputs are at level 0.
- **Reverse level `R(v)`**: how many node levels it takes to go from `v` down to an output,
  counting `v` itself, so `R(v)` is 1 plus the largest reverse level among the fanouts. An
  output has reverse level 0, because an output is not a node level. A node with no fanouts
  has `R(v) = 1`.
- **Maximum level `LevelMax`**: the largest arrival level over all nodes, plus the allowed
  growth (0 unless requested).
- **Required level** is `LevelMax + 1 - R(v)`, and **slack** is required level minus `L(v)`.

One observation drives everything: moving from a node to one of its fanouts raises the level by
at least 1 and lowers the reverse level by at least 1.

### A.2 The claim and what it means

The claim is `slack(v) ≥ 0` for every node `v`. Written without subtraction:

```
L(v) + R(v) ≤ LevelMax + 1
```

A path through `v` has `L(v)` node levels up to and including `v`, and `R(v) - 1` node levels
below it, so `L(v) + R(v) - 1` node levels in total. The claim says this is at most `LevelMax`:
the longest path through `v` is still a path, so it cannot be longer than the longest path in
the network. The required level is the largest level `v` may have for this to hold.

### A.3 The induction

The proof is by induction on `R(v)`. The induction hypothesis is: the claim holds for every
node `u` with `R(u) < R(v)`.

- If `R(v) = 0`, then `v` was never visited by the reverse traversal. Since `L(v) ≤ LevelMax`,
  the claim is immediate.
- Otherwise `R(v)` is 1 plus the largest reverse level among the fanouts of `v`. It is enough
  to show that every fanout `w` of `v` satisfies

```
(∗)  R(w) ≤ LevelMax - L(v)
```

because then the maximum is at most `LevelMax - L(v)`, and `R(v) ≤ 1 + LevelMax - L(v)`.

### A.4 One fanout

A fanout of a node is an output or a node.

**An output `w`.** `R(w) = 0`, and `L(v) ≤ LevelMax`, so (∗) holds. No induction hypothesis is
needed here.

**A node `u`.** Three facts:

1. **`L(u) ≥ L(v) + 1`.** `v` is a fanin of `u`, and `u` sits one level above its highest fanin.
2. **`R(u) < R(v)`.** `u` is one of the fanouts over which the maximum for `v` is taken.
3. **The claim holds for `u`.** This is the induction hypothesis, and fact 2 is what allows us
   to use it for `u`.

The chain:

```
R(u) ≤ LevelMax + 1 - L(u)            fact 3
     ≤ LevelMax + 1 - (L(v) + 1)      fact 1
     =  LevelMax - L(v)               which is (∗)
```

### A.5 Why the induction is legitimate

Fact 2 says the reverse level strictly decreases, so using the claim for `u` while proving it
for `v` is not circular. The induction ends at nodes with `R(v) = 1`: their fanouts are all
outputs (or they have none), so there is nothing left to recurse into.

### A.6 The bound is tight

Take a node `v` with `L(v) = LevelMax`. If `v` had a node fanout `u`, fact 1 would give
`L(u) ≥ LevelMax + 1`, contradicting the definition of `LevelMax`. So every fanout of `v` is an
output, the maximum is 0, `R(v) = 1`, and the slack is `LevelMax + 1 - 1 - LevelMax = 0`. This
is the driver of a critical output. So the claim cannot be improved to "slack ≥ 1".

### A.7 Intuition

Walk down from `v`, always to a fanout with the largest reverse level. Each step raises `L` by
at least 1 and lowers `R` by exactly 1, so `L + R` never decreases. The walk ends at a node of
level at least `L(v) + R(v) - 1`, and no node has level above `LevelMax`. The induction
hypothesis for `u` is the statement about the rest of the walk, and the "every fanout" form
also covers the fanouts that the walk does not take.

## Part B — The same proof in the Lean file

Part B uses the names of `LevelSlack.lean` and cites its lines. The table says where each step
of Part A lives; the sections after it follow the order of the Lean declarations.

| Step in Part A | In the Lean file |
|---|---|
| arrival level, reverse level, outputs at reverse level 0 (A.1) | fields `L_node`, `R_node`, `R_co` of `Net`, bound `hM` (B.2) |
| a fanout is a node or a CO (A.4) | `fanout_kind` (B.4) |
| fact 1, `L(u) ≥ L(v) + 1` | `fanin_level_le`, used as `h1` (B.4, B.5.6) |
| fact 2, `R(u) < R(v)` | `huR := le_lmax (g := N.R) hu` (B.5.6) |
| fact 3, the claim for `u` | `h2 := ih u hu' (by omega)` (B.5.6) |
| the chain | one `omega` call (B.5.6) |
| every fanout ≤ bound, so the maximum is | `lmax_le` (B.3, B.5.8) |
| the claim `L + R ≤ M + 1` | `L_add_R_le` (B.5) |
| slack ≥ 0 | `slack_nonneg` (B.6) |
| the bound is tight (A.6) | `slack_eq_zero_at_top` (B.6) |
| worked example (A.8) | `Mre` (B.8) |

### B.1. Vocabulary

| Lean name | Meaning | C source |
|---|---|---|
| `Kind.ci`, `Kind.node`, `Kind.co` | combinational input, logic node, combinational output | `ABC_OBJ_PI/BO`, `ABC_OBJ_NODE`, `ABC_OBJ_PO/BI` |
| `lmax g l` | largest `g u` over `u ∈ l`; 0 if `l` is empty | the `Level = Abc_MaxInt(Level, …)` loop |
| `L v` | arrival level | `Abc_ObjLevelNew`, `abcTiming.c:1264` |
| `R v` | reverse level | `Abc_ObjReverseLevelNew`, `abcTiming.c:1284` |
| `M` | any bound on the node levels; `LevelMax = Abc_NtkLevel(pNtk) + nMaxLevelIncrease` | `abcTiming.c:1374` |
| `reqLevel N M v` | `(M + 1) - R v`, as an integer | `Abc_ObjRequiredLevel`, `abcTiming.c:1308` |
| `slack N M v` | `reqLevel N M v - L v` | `abcRmInverters.c:543` |
| `hM`, `hv`, `hR` | "`M` bounds the node levels", "`v` is a node", "`R v ≤ n`" | |
| `hf`, `h1`, `huR`, `h2` | the sub-goal (∗) and the three facts about a fanout | |

Notation: `∀ u ∈ l, P u` means `∀ u, u ∈ l → P u`. `M - N.L v` is natural-number
subtraction; it behaves like ordinary subtraction because `hLv : N.L v ≤ M` is always in context.

### B.2. The model: `Net` (`LevelSlack.lean:96`)

```lean
structure Net (V : Type) where
  kind : V → Kind
  fanins : V → List V
  fanouts : V → List V
  fanouts_ok : ∀ v u, u ∈ fanouts v ↔ v ∈ fanins u
  ci_noFanins : ∀ v, kind v = Kind.ci → fanins v = []
  L : V → Nat
  L_node : ∀ v, kind v = Kind.node → L v = lmax L (fanins v) + cond (fanins v).isEmpty 0 1
  R : V → Nat
  R_co : ∀ v, kind v = Kind.co → R v = 0
  R_node : ∀ v, kind v = Kind.node → R v = 0 ∨ R v = 1 + lmax R (fanouts v)
```

A `Net` is a network together with two functions `L` and `R` that satisfy the two recurrences of
the C code. The theorems hold for every such pair, so they hold for the arrays the code computes.

| Field | What it says | Why it is there |
|---|---|---|
| `L_node` | `L v` = max over the fanins, +1 if `v` has fanins | `Abc_ObjLevelNew` (`abcTiming.c:1264-1271`) |
| `R_co` | a CO has reverse level 0 | COs are skipped by `Abc_NtkDfsReverse_rec` (`abcDfs.c:294`) and keep the fill value |
| `R_node` | a node has `R v = 1 +` max over the fanouts, or `R v = 0` if it was never visited | `Abc_ObjReverseLevelNew` (`abcTiming.c:1284-1294`) and the fill value (`:1377`) |
| `fanouts_ok` | `u ∈ fanouts v` exactly when `v ∈ fanins u` | the fanin and fanout lists agree |
| `ci_noFanins` | a CI has no fanins | a CI can never be a fanout |

### B.3. Four lemmas about `lmax`

| Lemma | Lines | Statement | Proof idea |
|---|---|---|---|
| `le_lmax` | 61-69 | `u ∈ l → g u ≤ lmax g l` | list induction; `u` is the head or in the tail |
| `lmax_le` | 71-78 | `(∀ u ∈ l, g u ≤ b) → lmax g l ≤ b` | list induction; both parts of the max are ≤ `b` |
| `cond_mem` | 81-84 | `u ∈ l → cond l.isEmpty 0 1 = 1` | a list with an element is not empty |
| `lmax_add_le` | 87-91 | `c ≤ b → (∀ u ∈ l, c + g u ≤ b) → c + lmax g l ≤ b` | `lmax_le` with bound `b - c` |

`lmax_le` is the "every element is ≤ b, so the maximum is ≤ b" step. `lmax_add_le` is its
additive form, used by the GIA proof.

### B.4. Two facts about the graph

**`fanout_kind` (lines 112-118).** If `u ∈ N.fanouts v` then `u` is a node or a CO.

```
h   : u ∈ N.fanouts v
hvi : v ∈ N.fanins u                 -- line 114, from fanouts_ok
⊢ N.kind u = Kind.node ∨ N.kind u = Kind.co
```

Case split on `N.kind u` (line 115). If `u` were a CI, `ci_noFanins` would make `fanins u` empty,
contradicting `hvi` (line 116). The other two cases are the two halves of the goal.

**`fanin_level_le` (lines 121-126).** A logic node is at least one level above each of its fanins:

```
h  : v ∈ N.fanins u
hu : N.kind u = Kind.node
⊢ N.L v + 1 ≤ N.L u
```

```
hLu  : N.L u = lmax N.L (N.fanins u) + cond (N.fanins u).isEmpty 0 1   -- L_node u hu
      rw [cond_mem h]  ⟹  hLu : N.L u = lmax N.L (N.fanins u) + 1      -- line 124
this : N.L v ≤ lmax N.L (N.fanins u)                                    -- le_lmax h, line 125
omega                                                                  -- line 126
```

The `+ 1` is present because `u` has a fanin, namely `v`.

### B.5. The core theorem `L_add_R_le` (lines 135-161)

#### B.5.1 Statement

```lean
theorem L_add_R_le (N : Net V) {M : Nat} (hM : ∀ v, N.kind v = Kind.node → N.L v ≤ M) :
    ∀ (n : Nat) (v : V), N.kind v = Kind.node → N.R v ≤ n → N.L v + N.R v ≤ M + 1
```

For every logic node `v`, arrival level plus reverse level is at most `M + 1`. This is the claim
in disguise: `L v + R v ≤ M + 1` is `L v ≤ (M + 1) - R v = reqLevel N M v`, which is `slack ≥ 0`.
The `n` is only the handle of the induction.

#### B.5.2 The induction (lines 137-143)

```lean
intro n
induction n with
| zero => …
| succ n ih => …
```

In the successor case the induction hypothesis is

```
ih : ∀ (v : V), N.kind v = Kind.node → N.R v ≤ n → N.L v + N.R v ≤ M + 1
```

A node `v` with `R v = k` gets its statement at `n = k`, and may use `ih`, which covers every
logic node with reverse level at most `k - 1`. That is strong induction on `R v`.

#### B.5.3 Base case `n = 0` (lines 139-142)

```
hv : N.kind v = Kind.node
hR : N.R v ≤ 0
⊢ N.L v + N.R v ≤ M + 1
```

`have := hM v hv` gives `N.L v ≤ M`, and `omega` closes.

#### B.5.4 The step, outer part (lines 143-148)

```
ih  : ∀ (v : V), N.kind v = Kind.node → N.R v ≤ n → N.L v + N.R v ≤ M + 1
v   : V
hv  : N.kind v = Kind.node
hR  : N.R v ≤ n + 1
hLv : N.L v ≤ M                           -- line 145
h   : N.R v = 1 + lmax N.R (N.fanouts v)  -- line 146, second disjunct of R_node
⊢ N.L v + N.R v ≤ M + 1
```

The first disjunct of `R_node`, `N.R v = 0`, is closed immediately by `omega` (line 147).

#### B.5.5 The plan: bound every fanout (lines 148-149)

It is enough to show

```
(∗)  hf : ∀ u ∈ N.fanouts v, N.R u ≤ M - N.L v
```

because then the max over the fanouts is at most `M - N.L v`, and adding 1 gives the goal. The
rest of the step proves (∗) for one fanout `u` at a time.

#### B.5.6 A logic-node fanout: the three facts (lines 150-156)

```
hu  : u ∈ N.fanouts v
⊢ N.R u ≤ M - N.L v

hvi : v ∈ N.fanins u                              -- line 151, from fanouts_ok
huR : N.R u ≤ lmax N.R (N.fanouts v)              -- line 152, le_lmax
hu' : N.kind u = Kind.node                        -- line 153, fanout_kind, node case
```

| Fact | Hypothesis | Meaning | Line |
|---|---|---|---|
| 2 | `huR : N.R u ≤ lmax N.R (N.fanouts v)` | with `h`, this is `R u ≤ R v - 1`: going downstream lowers the reverse level | 152 |
| 1 | `h1 : N.L v + 1 ≤ N.L u` | going downstream raises the level by at least 1 | 154, `fanin_level_le` |
| 3 | `h2 : N.L u + N.R u ≤ M + 1` | the theorem for `u`: the induction hypothesis | 155 |

Fact 3 is licensed by fact 2. In line 155, `ih u hu' (by omega)` must prove the side condition
`N.R u ≤ n`; `omega` proves it from `huR`, `h` and `hR`. That side condition is what blocks
using the induction hypothesis on `v` itself.

The chain (line 156, one `omega` call):

```
R u ≤ M + 1 - L u            from fact 3
    ≤ M + 1 - (L v + 1)      from fact 1
    =  M - L v               which is (∗) for this u
```

#### B.5.7 A CO fanout (lines 157-158)

```
hu' : N.kind u = Kind.co
```

`rw [N.R_co u hu']` turns the goal into `0 ≤ M - N.L v`, which `omega` closes using `hLv`. No
induction hypothesis is needed, and none is available: the theorem is about nodes only.

#### B.5.8 Closing the step (lines 159-161)

```
this : lmax N.R (N.fanouts v) ≤ M - N.L v     -- lmax_le hf
rw [h]                                         -- goal: N.L v + (1 + lmax N.R (N.fanouts v)) ≤ M + 1
omega                                          -- with this and hLv
```

#### B.5.9 Picture of the step

```
                fact 1: L(u) ≥ L(v) + 1
                fact 2: R(u) ≤ R(v) - 1
        v ─────────────────────────────▶ u   (u a logic node)
   L(v), R(v)                        L(u), R(u)

   fact 3 (induction hypothesis for u):  L(u) + R(u) ≤ M + 1
   ⟹  R(u) ≤ M + 1 - L(u) ≤ M + 1 - (L(v) + 1) = M - L(v)

   every fanout w has R(w) ≤ M - L(v)      (nodes by the chain, COs because R(w) = 0)
   ⟹  R(v) = 1 + max R(w) ≤ 1 + (M - L(v))
   ⟹  L(v) + R(v) ≤ M + 1
```

Intuitively, `L(v) + R(v) - 1` counts the node levels on the longest path through `v`. Walking
downstream from `v` along a fanout of maximal reverse level raises `L` by at least 1 and lowers
`R` by exactly 1, so `L + R` never decreases along the walk, which ends at a node of level at
least `L(v) + R(v) - 1`. No node has level above `M`. The induction hypothesis for `u` is the
statement about the rest of that walk.

### B.6. From the invariant to slack

```lean
def reqLevel (N : Net V) (M : Nat) (v : V) : Int := (M + 1) - N.R v      -- line 164
def slack (N : Net V) (M : Nat) (v : V) : Int := reqLevel N M v - N.L v  -- line 167
```

| Theorem | Lines | Statement | Proof |
|---|---|---|---|
| `slack_nonneg` | 172-176 | `0 ≤ slack N M v` | `L_add_R_le N hM (N.R v) v hv (Nat.le_refl _)`, then `omega` |
| `le_reqLevel` | 179-182 | `N.L v ≤ M + 1 - N.R v` | the same instance of `L_add_R_le` |
| `slack_eq_zero_at_top` | 187-200 | if `N.L v = M` and `N.R v = 1 + lmax N.R (N.fanouts v)`, then `N.R v = 1` and `slack N M v = 0` | below |

In `slack_nonneg` the instantiation `L_add_R_le N hM (N.R v) v hv (Nat.le_refl _)` uses `n = R v`
and proves `R v ≤ n` by reflexivity.

**`slack_eq_zero_at_top`.** A node at level `M` has no logic fanout: by `fanin_level_le` that
fanout would have level at least `M + 1`, contradicting `hM` (lines 194-196). So every fanout is
a CO with reverse level 0 (line 197), and `lmax_le` gives

```
h0 : lmax N.R (N.fanouts v) = 0
```

With `hRv`, this is `N.R v = 1`. Then `reqLevel = M + 1 - 1 = M` and `slack = M - L v = 0`.

This is why "slack ≥ 0" cannot be improved to "slack ≥ 1".

### B.7. The GIA variant

GIA (`giaUtil.c`) uses a shifted convention. `Gia_ManReverseLevel` (`:653`) propagates only
through AND nodes, so a node driving only COs has reverse level 0, and `Gia_ManComputeSlacks`
(`:721`) returns `nLevels - L - R`.

```lean
structure GiaNet (V : Type) extends Net V where
  andFanouts : V → List V
  andFanouts_ok : ∀ v u, u ∈ andFanouts v ↔ (u ∈ fanouts v ∧ kind u = Kind.node)
  Rg : V → Nat
  Rg_co : ∀ v, kind v = Kind.co → Rg v = 0
  Rg_node : ∀ v, kind v ≠ Kind.co → Rg v = lmax (fun u => Rg u + 1) (andFanouts v)
```

`L_add_Rg_le` (lines 216-237) is the same induction with three differences:

| | `L_add_R_le` | `L_add_Rg_le` |
|---|---|---|
| objects covered | logic nodes | everything that is not a CO |
| fanouts considered | all fanouts `N.fanouts v` | only node fanouts `G.andFanouts v` |
| CO case | needed (`R_co`) | not needed; COs are excluded by `andFanouts_ok` |
| bound for one fanout | `N.R u ≤ M - N.L v` | `G.L v + (G.Rg u + 1) ≤ N` (additive, line 227) |
| closing lemma | `lmax_le` | `lmax_add_le` (line 236) |

The facts are the same: `huR : G.Rg u + 1 ≤ lmax (fun u => G.Rg u + 1) (G.andFanouts v)` (fact 2,
line 232), `h1 := fanin_level_le G.toNet hvi hu''` (fact 1, line 233), `h2 := ih u _ (by omega)`
(fact 3, line 234: `have h2 := ih u (by rw [hu'']; simp) (by omega)`). `gia_slack_nonneg` (lines 240-247) then handles COs separately using
`Rg_co` and `hN`.

### B.8. The worked circuit `Mre` (lines 252-387)

PIs `a, b, c, d`; nodes `x = a·b`, `y = c·d`, `x2 = x·c`, `y2 = y·d`, `z = x2·y2`, `w = y·a`;
POs `oz = z`, `ow = w`. This is the harness's `mre_typical.aig`.

```mermaid
flowchart LR
    subgraph L0["Level 0"]
        a; b; c; d
    end
    subgraph L1["Level 1"]
        x["x = a·b"]; y["y = c·d"]
    end
    subgraph L2["Level 2"]
        x2["x2 = x·c"]; y2["y2 = y·d"]; w["w = y·a"]
    end
    subgraph L3["Level 3"]
        z["z = x2·y2"]
    end
    oz[oz]; ow[ow]
    a --> x; b --> x; c --> y; d --> y
    x --> x2; c --> x2; y --> y2; d --> y2; y --> w; a --> w
    x2 --> z; y2 --> z; z --> oz; w --> ow
```

`Mre.net : Net Obj` (line 305) is this circuit with `L` (line 289), `R` (line 298), and proofs
that the fields of `Net` hold (lines 309-315, each by case analysis on the objects). `levelMax`
(line 317) is `hM` for `M = 3`.

| `v` | `fanouts` | `L` | `R` | `reqLevel = 4 - R` | `slack` |
|---|---|---|---|---|---|
| `x` | `[x2]` | 1 | 3 | 1 | 0 |
| `y` | `[y2, w]` | 1 | 3 | 1 | 0 |
| `x2` | `[z]` | 2 | 2 | 2 | 0 |
| `y2` | `[z]` | 2 | 2 | 2 | 0 |
| `z` | `[oz]` | 3 | 1 | 3 | 0 |
| `w` | `[ow]` | 2 | 1 | 3 | 1 |

These numbers are checked in Lean:

| Check | Line | Result |
|---|---|---|
| typical: slacks of `x y x2 y2 z w` | 323 | `[0, 0, 0, 0, 0, 1]`, by `decide` |
| boundary: `slack net 3 Obj.z = 0 ∧ net.R Obj.z = 1` | 327 | proved with `slack_eq_zero_at_top` |
| negative: `3 - R z - L z` | 333 | `-1`: GIA's formula with `Abc_Ntk` reverse levels is not the slack |
| negative: `3 + 1 - 2 - L z` | 336 | `-1`: counting the PO as reverse level 1 is wrong |

The harness prints the same table (`/tmp/harness -t /tmp/levslack_aig/mre_typical.aig`).

#### B.8.1 The induction traced on the circuit

`M = 3`. Nodes are handled in order of `R`, and each uses the nodes with smaller `R`.

| `n` | `v` | `L(v)` | fanout `u` | fact 2: `R(u) ≤ R(v) - 1` | fact 1: `L(u) ≥ L(v) + 1` | fact 3: `L(u) + R(u) ≤ 4` | (∗): `R(u) ≤ 3 - L(v)` | result |
|---|---|---|---|---|---|---|---|---|
| 1 | `z` | 3 | `oz` (CO) | `R = 0` | — | — | `0 ≤ 0` | `R(z) = 1`, `3 + 1 = 4` |
| 1 | `w` | 2 | `ow` (CO) | `R = 0` | — | — | `0 ≤ 1` | `R(w) = 1`, `2 + 1 = 3` |
| 2 | `x2` | 2 | `z` | `1 ≤ 1` | `3 ≥ 3` | `4 ≤ 4` | `1 ≤ 1` | `R(x2) = 2`, `4` |
| 2 | `y2` | 2 | `z` | `1 ≤ 1` | `3 ≥ 3` | `4 ≤ 4` | `1 ≤ 1` | `R(y2) = 2`, `4` |
| 3 | `x` | 1 | `x2` | `2 ≤ 2` | `2 ≥ 2` | `4 ≤ 4` | `2 ≤ 2` | `R(x) = 3`, `4` |
| 3 | `y` | 1 | `y2`, `w` | `2 ≤ 2`, `1 ≤ 2` | `2 ≥ 2`, `2 ≥ 2` | `4 ≤ 4`, `3 ≤ 4` | `2 ≤ 2`, `1 ≤ 2` | `R(y) = 1 + max(2, 1) = 3`, `4` |

Every node ends at `L + R ≤ 4`. For `x, x2, y, y2, z` the sum is exactly 4 (slack 0); for `w`
it is 3 (slack 1).

#### B.8.2 The same circuit under GIA

`Mre.gia : GiaNet Obj` (line 364) uses `Lg` (line 341, POs carry the level of their driver) and
`Rg` (line 348). For nodes `Rg v = R v - 1`: `z` and `w` have `Rg = 0`, `x2, y2` have 1,
`x, y` have 2. The GIA slacks `3 - Lg - Rg` of `x y x2 y2 z w`, the PI `a`, and the PO `oz` are
`[0, 0, 0, 0, 0, 1, 0, 0]`, checked by `decide` at line 386.

### B.9. How the theorems fit together

```mermaid
flowchart TD
    lmax["lmax (def)"] --> le_lmax["le_lmax"]
    lmax --> lmax_le["lmax_le"]
    lmax_le --> lmax_add_le["lmax_add_le"]
    cond_mem["cond_mem"] --> fanin_level_le["fanin_level_le"]
    le_lmax --> fanin_level_le
    fanin_level_le --> L_add_R_le["L_add_R_le (core invariant)"]
    fanout_kind["fanout_kind"] --> L_add_R_le
    le_lmax --> L_add_R_le
    lmax_le --> L_add_R_le
    L_add_R_le --> slack_nonneg["slack_nonneg"]
    L_add_R_le --> le_reqLevel["le_reqLevel"]
    fanout_kind --> slack_eq_zero_at_top["slack_eq_zero_at_top"]
    fanin_level_le --> slack_eq_zero_at_top
    lmax_le --> slack_eq_zero_at_top
    fanin_level_le --> L_add_Rg_le["L_add_Rg_le (GIA)"]
    le_lmax --> L_add_Rg_le
    lmax_add_le --> L_add_Rg_le
    L_add_Rg_le --> gia_slack_nonneg["gia_slack_nonneg"]
```

The script was checked to follow the reasoning of Section B.5: each ingredient of the step was
removed or weakened in a scratch copy, and each change broke the proof where expected.

| Change to `L_add_R_le` | Result |
|---|---|
| drop fact 1 (line 154) | fails at line 156 |
| drop fact 3 (line 155) | fails at the combine step |
| weaken fact 1 to `N.L v ≤ N.L u`, without the `+ 1` | fails at line 156 |
| drop `R_co` in the CO case (line 157) | fails in the CO case |
| apply `ih` to `v` instead of `u` | the side condition `N.R v ≤ n` is unprovable |
| unmodified file | passes |

ABC's own code agrees on real instances: `harness.c` lets ABC compute the levels on 312 file
designs and 3000 random in-memory AIGs (312,120 nodes, 62,783 of them dangling) and finds 0
negative slacks and 0 recurrence violations across `Abc_Ntk`, `Aig_Man` and GIA.

### B.10. Scope

- `Net` takes `L` and `R` as functions satisfying the two recurrences. That the arrays computed
  by `Abc_NtkLevel` and `Abc_NtkStartReverseLevels` satisfy them is by inspection of the code
  and by the runtime check above, not by the Lean proof.
- The claim is about levels as computed by `Abc_NtkStartReverseLevels`. During rewriting,
  `Abc_NtkUpdate` (`abcTiming.c:1517`) updates levels incrementally with `LevelMax` frozen; that
  algorithm is not covered. A negative slack then would mean a required-time violation.
- The Abc_Ntk slack is used by `rd_inv` (`Abc_NtkRmInverter`), which requires a strashed AIG.
