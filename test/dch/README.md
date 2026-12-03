# DCH SAT internals tests (`dch`)

Covers how choice verification (`dch`) uses the SAT solver, one step at a time top-down. Binary: `dch` (`DchTest`).

Run a single case from `build/`:
```bash
./test/dch/dch --gtest_filter="DchTest.ResimulateCexSplitsFalseCandidate"
```

## Tests

- `DchTest, PrepareSatCallCollectsVars` : Step 1 of the SAT usage in choice verification: prepare the SAT call. Before the first `sat_solver_solve`, the choicing manager maps every touched AIG node to a fresh Tseitin variable through `pSatVars[Node->Id]` (`Dch_ObjSatNum`). The mapping starts empty (slot 0 = unassigned), variable 1 is reserved for the constant-1 node of the fraig AIG, and nodes interior to a supergate (single-fanout AND cone) are folded: they never get a variable of their own.
- `DchTest, ComplementedEdgeBlocksSupergateFolding` : Step 1b: variable collection across a complemented edge. `Dch_CollectSuper_rec` stops descending at a complemented edge, so the fold of a single-fanout AND cone ends there: the node behind the edge becomes a frontier node with its own variable and clauses. The complement is absorbed into the leaf literal polarity (`Dch_AddClausesSuper`).
- `DchTest, NodesAreEquivProvesEquivalentPair` : Step 2: the assumption miter on a provably equivalent pair. With `fPolarFlip = 0` and `fPhase = 0`, `Dch_NodesAreEquiv` solves assumptions (A=1,B=0) then (A=0,B=1); both UNSAT proves the equivalence and each solve records it as a learned clause. The solver is not created up front: the first call does the internal recycle.
- `DchTest, NodesAreEquivFindsCounterexample` : Step 2, continued: the assumption miter on a pair with a counterexample. The first solve (A=1, C=0) is satisfiable, so the equivalence is disproved after one solve, nothing is learned on the SAT path, and the solver keeps the counterexample model that `Dch_ManResimulateCex` consumes in the next step.
- `DchTest, ResimulateCexSplitsFalseCandidate` : Step 3: counterexample resimulation splits the false candidate class. `Dch_ManResimulateCex` runs when `Dch_NodesAreEquiv` returns 0: random simulation believed a pair equivalent, SAT disproved it, and the counterexample input pattern is re-simulated so the class manager can split the class. The candidate class is forged through hand-written simulation words (the one shortcut); everything else is the real machinery, including the callback swap to the single-pattern comparators that production makes after candidate building (dchSim.c).
