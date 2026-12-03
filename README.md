# TestABC
[![.github/workflows/build-posix.yml](https://github.com/wjrforcyber/TestABC/actions/workflows/build-posix.yml/badge.svg)](https://github.com/wjrforcyber/TestABC/actions/workflows/build-posix.yml)
[![.github/workflows/build-posix-cmake.yml](https://github.com/wjrforcyber/TestABC/actions/workflows/build-posix-cmake.yml/badge.svg)](https://github.com/wjrforcyber/TestABC/actions/workflows/build-posix-cmake.yml)

This is a fork version of the original Berkeley's [ABC](https://github.com/berkeley-abc/abc), which I use to write unit test in `test` folder. This probably won't be updated to the upstream since there are too many nit-picky tests, these tests are designed to be as minimum as possible to verify if the implementation align with your concept, and at the same time, help check the bug point if it exists.
<br>These tests would be a set of really helpful tutorials for correctly using each one of the interfaces. 

## 🔨 Build
The test framework is Googletest, it was added in the original ABC in CMake file, simple build with CMake:
```bash
mkdir build
cd build
cmake -DCMAKE_BUILD_TYPE=Debug ..
make
```
> [!TIP]
> I suggest you enable `-DCMAKE_BUILD_TYPE=Debug` to get symbol table, so that you could launch lldb, gdb, etc. to debug if anything goes wrong. This is a simple example, personally I recommend you build it with Ninja, by default full load on threads. You could provide customized namespace if you want. Check workflow file for detail. Or just

```bash
cmake -G Ninja -DCMAKE_BUILD_TYPE=Debug -B build
cmake --build build
```

You could trigger all tests by typing
```bash
cd build
ctest --verbose --output-on-failure
```
Or trigger a single test by
```bash
ctest -R TEST_CASE_NAME --verbose
```

## 🧪 Tests
Each test subfolder holds its own tests and describes them in its own README:

| Folder | Binary | Covers |
|--------|--------|--------|
| [test/aig/](test/aig/README.md)        | `aig`     | AIG construction, simulation, MUX/XOR detection, choices, cuts |
| [test/gia/](test/gia/README.md)        | `gia`     | GIA manager, single-op conversions, GIA cut store |
| [test/sop/](test/sop/README.md)        | `sop`     | SOP covers |
| [test/truth/](test/truth/README.md)    | `tt`      | truth tables |
| [test/util/](test/util/README.md)      | `util`    | utilities |
| [test/miniaig/](test/miniaig/README.md)| `miniaig` | MiniAIG |
| [test/bal/](test/bal/README.md)        | `bal`     | balance internals (`abcBalance.c`) |
| [test/refactor/](test/refactor/README.md) | `refactor` | refactor internals (`abcRefactor.c`) |
| [test/dch/](test/dch/README.md)        | `dch`     | dch SAT internals (choice verification) |
