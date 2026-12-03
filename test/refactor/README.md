# Refactor internals tests (`refactor`)

Covers the internals of the `refactor` command, i.e. `Abc_NodeRefactor` in `src/base/abci/abcRefactor.c`, one step at a time top-down. Binary: `refactor` (`RefactorTest`).

Run a single case from `build/`:
```bash
./test/refactor/refactor --gtest_filter="RefactorTest.ConeTruthBuildsRootTableFromTheCut"
```

## Tests

- `RefactorTest, NodeRefactorCollapsesConeIntoFactoredForm` : Step 1 of refactoring: one node goes through the whole pipeline (`Abc_NodeRefactor`). For each node, refactor writes down the function of the node's cone as a truth table, builds a new implementation of that function (a factored form, a `Dec_Graph_t` proposal or NULL), and keeps the new one only if it needs fewer AND gates than the nodes it makes removable. The cone in the test is redundant on purpose: `(a & b) & (a + b)` is just `a & b`.
- `RefactorTest, ConeTruthBuildsRootTableFromTheCut` : Step 2 of refactoring: the truth table of the window (`Abc_NodeConeTruth`). One bit per assignment of the cut leaves, with leaf 0 in bit 0 of the row number. Variable `i` has the fixed table `vVars[i]` (`0xaaaa...` for i = 0, `0xcccc...` for i = 1). The walk (`Abc_NodeConeCollect`) lists every AND once, a node after its fanins; every leaf gets its variable table and every listed node becomes the AND of its fanins' tables, inverted on complemented edges. Each node keeps its table in `pCopy`.
- `RefactorTest, ConeTruthSlotsFollowTheWalkPositions` : Step 2, the storage: a slot of `vFuncs` belongs to a position in the walk, not to a node. The pool only grows (a slot is added when the walk lists more nodes than the pool has), so the node at position `i` is given slot `i` on every call, and a table reached through `pCopy` is good only until the next call.
- `RefactorTest, ConeIsConstScansEveryWord` : Step 3 of refactoring: telling a constant table (`Abc_NodeConeIsConst0`/`Abc_NodeConeIsConst1`). The check scans every word of the table.
- `RefactorTest, NodeRefactorTakesConstantShortcut` : Step 3, continued: a constant window skips the refactoring. Structural hashing simplifies only what one gate shows it, so a window whose truth table is constant (`x & x`, `x & !x`, ...) is replaced directly without building a factored form.
