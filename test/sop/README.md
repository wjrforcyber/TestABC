# SOP tests (`sop`)

Covers SOP cover creation and validation (`Kit_Sop*` interfaces). Binary: `sop` (`SopTest`).

Run a single case from `build/`:
```bash
./test/sop/sop --gtest_filter="SopTest.SopCreateXorSpecial"
```

## Tests

- `SopTest, SopStart` : Creates an uninitialized SOP cover with `nCubes` and `nVars`. All literals are initialized to `'-'` (don't-care) and all outputs to `'1'` (on-set).
- `SopTest, SopRegister` : Registers (copies) a SOP string into the memory manager. Returns NULL if input is NULL.
- `SopTest, SopCreateFromTruth` : Creates SOP from truth table (minterm-level, no minimization). Each cube represents one true minterm. Uses 32-bit unsigned array format.
- `SopTest, SopCreateFromIsop` : Creates SOP from ISOP (Irredundant Sum-of-Products) cover representation. ISOP uses 2 bits per variable: `00`=don't-care, `01`=0, `10`=1.
- `SopTest, SopCreateFromTruthIsop` : Creates minimized SOP from truth table using ISOP algorithm. Uses 64-bit word array format. Handles constant 0/1 specially.
- `SopTest, SopCreateXorSpecial` : Creates compact XOR representation using 'x' marker. For 2-input XOR, produces "11 x\n" instead of explicit cubes. ABC's internal optimization for XOR detection.
- `SopTest, SopCheck` : Validates SOP string integrity. Checks: (1) cube size matches fanin count, (2) valid output chars ('0','1','x','n'), (3) proper newlines, (4) consistent phase (no mixed on-set/off-set).
