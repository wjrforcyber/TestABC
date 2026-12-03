# AIG tests (`aig`)

Covers AIG construction, structural analysis, simulation, MUX/XOR detection, choices, resubstitution, and AIG-level cut enumeration. Test binaries: `aig` (`AigTest`, `AigCutTest`).

Run a single case from `build/`:
```bash
./test/aig/aig --gtest_filter="AigCutTest.CutTreeCollect"
```

## AIG manager

- `AigTest, ConstructAig` : Construct a 2 input and 1 output AIG(A single AND node).
- `AigTest, StructureAnalysisAig` : Analysis complemented attributes on simple AIG.
- `AigTest, PhasesAig` : Phases are actually initialized in AIG when you call function `Abc_Obj_t * Abc_AigAnd( Abc_Aig_t * pMan, Abc_Obj_t * p0, Abc_Obj_t * p1 )`. It is determined by 4 factors, the **complemented attributes** and **regular node phases** of both $p_0$ and $p_1$.
<p align="center">
    <img src="../../resources/images/2inputs4cases.png" width="250"/>
</p>

- `AigTest, SimulationAig` : Simulation on every condition of a 2 input AND gate. It shows a way isolated from `resub` to perform an exact simulation.

> [!CAUTION]
> Do notice that the simulation process in this method use the `pData` in `Abc_Obj_t`, it is a multipurpose pointer, so be careful when mixing different kinds of interfaces, this should be avoided or add additional pointers. Eg, some choices interfaces visit `pData` to access candidates, which might have conflicts.

- `AigTest, SimulationManualCompAig` : Showcase on analyzing simulation on same structure cases with manually changed complemented attributes.
- `AigTest, Simulation6InputsAig` : Give a detailed analysis on a 6-input window from a case i10.aig. Show the exact simulation result in some internal nodes. Check this example to get a deep comprehension about the phases and node encoding process. The window is structured as below:
<p align="center">
    <img src="../../resources/images/SimulationCase.png" width="250"/>
</p>

- `AigTest, NameObjAig` : Assign name to object in network.
- `AigTest, IsMuxAig` : Detecting if the current node is the root of a MUX. It is detecting a two level AIG, check the inverted attribute of the **children and grand children**. The tested example is shown below:
<p align="center">
    <img src="../../resources/images/MuxDetection.png" width="150"/>
</p>

- `AigTest, IsMuxControlAig` : Check if the node is MUX control node type. This one uses the case in `AigTest, IsMuxAig`, the control node is the node $pi_0$.
- `AigTest, RecITEMUXAig` : Recognize a MUX and return control("if") node, "then" node, "else" node based on IFE(if-then-else) logic.
> [!NOTE]
> The "then" and "else" nodes can be complemented.

- `AigTest, IsXORAig` : Check if a root node is a XOR/NXOR root node. Since the phase of the root can be changed easily, actually this interface will return true on the following 4 different cases.
> [!NOTE]
> $(a)$ and $(b)$ are XOR and $(c)$ and $(d)$ are NXOR.

<p align="center">
    <img src="../../resources/images/xor.png" width="600"/>
</p>

- `AigTest, XORSelfAntiDualAig` : Self-anti-dual case on XOR, which could also be seen as case $(a)$ to case $(b)$ from `AigTest, IsXORAig`.

- `AigTest, ReadFromFileAig` : Read an AIG from file.
- `AigTest, DualPropertyMig` : Self-dual function simulation on aig, using a majority gate as an example.
<br> The majority function is self-dual $f = xy \lor yz \lor zx$, $f^d = \overline{(\bar{x} \bar{y} \lor \bar{y} \bar{z} \lor \bar{z} \bar{x})}$, $f = f^d$.

- `AigTest, CollectSingleAndAig` : Collecting nodes using DFS on a single target node on AIG.
- `AigTest, DuplicateAig` : Duplicate an AIG network.
- `AigTest, LevelTagAig` : Calculate level of each AND gate.
> [!NOTE]
> CI levels are 0.

- `AigTest, ReverseLevelAig` : Reverse level calculation and could be used to further calculate the level slack.
> [!NOTE]
> `Abc_ObjRequiredLevel` should be called after `Abc_NtkStartReverseLevels`, or the reverse level `pNtk->vLevelsR` will be `NULL`.

- `AigTest, ResubAig` : Apply resubstitution to a network. This case is from Figure 3.2.2 from [paper](https://people.eecs.berkeley.edu/~alanmi/publications/2006/iwls06_sls.pdf).

- `AigTest, ResubSingleNodeAig` : Apply resubstitution to a single node. Case is the same as mentioned above.

- `AigTest, ChoiceXORNoChoice` : Take XOR case (a) and case (b) as an example (in case `AigTest, IsXORAig`), they won't create choices since they are hashed to be the same. This is actually a structural hash experiment.

- `AigTest, ChoiceXORChoice` : Manually construct a choice network. Take XOR case (a) and case (c) as an example (in case `AigTest, IsXORAig`).

## Cuts

- `AigCutTest, CutTruthVarNumAig` : Testing the number of words needed to be allocated for a number of variables, node that in ABC, a word length is always considered as 32 bits.
- `AigCutTest, CutCollect` : Collecting cuts on a single AND node. Use the example AIG case from `AigTest, Simulation6InputsAig`. Note that the $n_{th}$ leaf of the cut shows the $n_{th}$ variable in simulation.
- `AigCutTest, CutLeavesSizeCollect` : Check the cut set difference when modifying the cut max leaf size.
> [!NOTE]
> Trivial cut is always the first one, which only contain the node itself. You will see the check in this example.

- `AigCutTest, CutTreeCollect`: Collect tree cuts at a node. The case used in test is shown in the following figure.
<p align="center">
    <img src="../../resources/images/TreeCut.png" width="300"/>
</p>

- `AigCutTest, CutTreeCollectDiamond` : Collect tree cuts across a reconvergence diamond (MUX/XOR shape). The "tree" rule stops a cut at every fanin with more than one fanout, except the fanins matching `Abc_NodeIsMuxControlType` (abcUtil.c): two fanouts that rejoin one level below. This test builds such a diamond (`nC`/`nX` each drive both branches `n1`/`n2`, rejoining in `nD`) and proves that tree-cut enumeration goes *past* the two-fanout diamond nodes, so they end up strictly inside a cut, while a genuinely shared node (two fanouts that do not rejoin) is never passed through and always shows up as a leaf.

- `AigCutTest, CutLeavesSizeCollectReal` : Every node type should have cuts, even only a single trivial one.
- `AigCutTest, CutTruthSimTruth` : Test the value of cut truth calculation, the result should be the same as `Abc_ManResubSimulate`'s results. (However, this is not always the case, by using `Abc_ManResubSimulate`, phase should also be considered.)
<p align="center">
    <img src="../../resources/images/CutSimTruth.png" width="300"/>
</p>
