# Balance internals tests (`bal`)

Covers the internals of the `balance` command, i.e. `Abc_NtkBalance` in `src/base/abci/abcBalance.c`, one step at a time top-down. Binary: `bal` (`BalTest`).

Run a single case from `build/`:
```bash
./test/bal/bal --gtest_filter="BalTest.BalanceRecRebuildsChainAsTree"
```

## Cone walk (`Abc_NodeBalanceCone_rec` / `Abc_NodeBalanceCone`)

- `BalTest, ConeRecCollectsAndChainInputs` : Step 1 of balancing: collect the inputs of a chained AND gate. An AIG can only hold 2-input gates, so the 4-input AND `a*b*c*d` is stored as a chain; the walk keeps going through every fanin that is itself an AND node with a positive edge. The order is child0-first (`Abc_AigAndCreate` stores the fanin with the smaller object Id as child0), so the walk collects `d, c, a, b` rather than `a, b, c, d`.
- `BalTest, ConeRecStopsAtComplementedEdge` : Step 2: a complemented edge ends the walk. `x & (y & z)` is a 3-input AND while `x & !(y & z)` is not, so a complemented edge is a leaf whether it points at a PI or at an AND gate. The literal is pushed as it is, complement bit included.
- `BalTest, ConeRecStopsAtSharedAnd` : Step 2, continued: an AND gate shared with other gates is a leaf. Crossing it would mean rebuilding its logic inside the gate being balanced, so the walk stops at an AND with more than one fanout. Options `-d` (fDuplicate) and `-s` (fSelective) remove this stop; for the walk they act identically.
- `BalTest, ConeRecReportsRepeatedLiteral` : Step 3: the return value 1, a literal reached twice. `x & x = x`, so `(a & b) & (a & c)` is the 3-input AND `a & b & c`; the literal is not pushed a second time and 1 travels up the recursion, while the walk is not cut short.
- `BalTest, ConeRecReportsContradiction` : Step 4: the return value -1, a literal and its complement. `b & !b = 0` makes the whole gate constant 0, and that verdict wins over a repeated literal.
- `BalTest, ConeUsesOneScratchListPerDepth` : Step 5: the wrapper `Abc_NodeBalanceCone` hands each recursion depth its own scratch list, since `Abc_NodeBalance_rec` works through its list one input at a time and recurses.
- `BalTest, ConeCleansUpAndEmptiesOnContradiction` : Step 5, continued: what the wrapper does around the walk — clears the marks left behind and empties the list when the walk reported a contradiction.

## Balance core (`Abc_NodeBalance_rec`)

- `BalTest, BalanceRecRebuildsChainAsTree` : Step 6: the core `Abc_NodeBalance_rec` rebuilds a chained AND gate as a balanced tree.
- `BalTest, CompareLevelsDecreaseSortsLatestFirst` : Step 7: the sort key `Abc_NodeCompareLevelsDecrease`. After the inputs of a gate were rebuilt, the core sorts them "latest first".
- `BalTest, PushUniqueOrderByLevelKeepsLatestFirst` : Step 7, continued: the ordered insertion `Abc_VecObjPushUniqueOrderByLevel` used by the merge loop, which takes the two earliest inputs out each round.
- `BalTest, BalanceRecPairsEarliestInputsFirst` : Step 7, continued: the core re-arranges the inputs by arrival level, so each merge round pairs the two earliest inputs first.
