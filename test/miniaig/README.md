# MiniAIG tests (`miniaig`)

Covers the MiniAIG format. Binary: `miniaig` (`GiaTest`).

Run a single case from `build/`:
```bash
./test/miniaig/miniaig --gtest_filter="GiaTest.GiaCollectFanoutInfo"
```

## Tests

- `GiaTest, GiaCollectFanoutInfo` : Test the efficiency of minaig compared to aig and gia structure. (Only has time comparison for now.)
