# Truth table tests (`tt`)

Covers truth table reading and word/bit manipulation. Binary: `tt` (`TTTest`, `TTest`).

Run a single case from `build/`:
```bash
./test/truth/tt --gtest_filter="TTest.GetBitTT"
```

## Tests

- `TTTest, ReadTT` : Show the direct interface on reading truth table into abc.
  1. Check for case.
  2. Check for ignoring leading `0x`.
  3. Check for MSB(order).
  4. Check for returned number of variables.

- `TTest, InvertWordTT` : Get the inverted truth table of specified number of words.

- `TTest, GetWordNum` : Get the required number of (`unsigned long`)words given a specified number of variables.

- `TTest, GetBitTT` : Show the `k`(indexed) bit of a (unsigned long) word array.
This interface works as follows, the `k >> 6` means `k` divides 64, `k & 63` means the modulo operation `k % 64`. So it first **shifts** to the target word and then **shifts** to the moduloed bit in the target word, and then extract it by `& 1`.

<p align="center">
    <img src="../../resources/images/ttGetBit.png" width="600"/>
</p>
