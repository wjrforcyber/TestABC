# GIA tests (`gia`)

Covers the GIA manager, single-operation conversions between `Gia`/`Aig`/`Ntk`, choice building from snapshots, and the GIA cut store (`giaCut.c`). Binaries: `gia` (`GiaTest`, `GiaSingleOperation`, `GiaSamples`, `GiaCutTest`).

Run a single case from `build/`:
```bash
./test/gia/gia --gtest_filter="GiaCutTest.ExtractCuts_SimpleGia"
```

## GIA manager

- `GiaTest, CanAllocateGiaManager` : Allocate and free a `Gia` manager.
- `GiaTest, CanAddACi` : Append a combinational input to the GIA.
- `GiaTest, CanAddACo` : Append a combinational output to the GIA.
- `GiaTest, CanAddAnAndGate` : Append an AND gate to the GIA.
- `GiaTest, GiaCollectFanoutInfo` : Standard process on collecting fanout information.
> [!NOTE]
> The interface `Gia_ObjFanoutNum` can not be used alone, you should call `Gia_ManStaticFanoutStart` and `Gia_ManStaticFanoutStop` before and after the fanout information collection.

## Single operations

- `GiaSingleOperation, Gia2Aig` : `Gia` manager transform to `Aig` manager.
- `GiaSingleOperation, Aig2Gia` : `Aig` manager transform to `Gia` manager with `&cec` interface verified.
- `GiaSingleOperation, Gia2AigForOpt` : ABC9 to ABC for optimization. There's no direct manager in old rw/rf/b, so should be transformed to `Ntk` level. An example of balance is given here.
- `GiaSingleOperation, Gia2AigForOptBack` : ABC9 to ABC for optimization. Then back to `Gia` manager. Omit as much high level structure as possible. An example with `balance` is shown here.
- `GiaSingleOperation, GiaOnMapperNf9` : Simple interface on `&nf` mapper.
- `GiaSingleOperation, StimeChecking` : Give the delay and area mapping result of a mapped circuit with `&nf` mapper.

## Choices

- `GiaSamples, FormChoicesWith3Samples` : Construct choice network using 3 snapshots from `Gia` network.

## GIA cuts

- `GiaCutTest, CanAllocAndFreeSto` : Allocate and free the GIA cut store `Gia_Sto_t` (`Gia_StoAlloc`/`Gia_StoFree`). The struct is opaque (defined only inside giaCut.c), so the store is exercised through the exported functions only.
- `GiaCutTest, CanAllocAndFreeStoWithCutMin` : Same allocation with `fCutMin` enabled.
- `GiaCutTest, ComputeCutsIncremental_SimpleGia` : Incremental cut computation through the per-type entry points `Gia_StoComputeCutsConst0`/`Ci`/`Node`. Every AND owns its size-2 self-cut `{fan0, fan1}`, checked indirectly via `Gia_ManCountSelfCuts == Gia_ManAndNum`.
- `GiaCutTest, ComputeCutsIncremental_ChainGia` : Same check on a chained AND `((a & b) & c)`.
- `GiaCutTest, StoComputeCutsRunsOnSimpleGia` : The driver `Gia_StoComputeCuts` is void and frees its own store; assert it runs clean and leaves the input GIA unchanged (object and AND counts intact).
- `GiaCutTest, SelectOneCut_SkipsBelowThresholdAndPicksFirstQualifying` : On a synthetic packed cut store (`Sdb_ForEachCut` layout `[nCuts, (nLeaves, leaves..., iFunc)...]`), `Gia_StoSelectOneCut` skips cuts below `nCutSizeMin` and picks the first qualifying one.
- `GiaCutTest, SelectOneCut_ReturnsZeroWhenNoneQualifyOrEmpty` : `Gia_StoSelectOneCut` returns 0 and leaves the output empty when no cut meets the minimum, or when the node has no cuts at all.
- `GiaCutTest, ExtractCuts_SimpleGia` : `Gia_ManExtractCuts` selects a deterministic cut per object; on the simple GIA only the AND has a size-2 cut `{a, b}`.
