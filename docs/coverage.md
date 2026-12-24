# Test coverage

On 24 December 2026, a clean Linux run of `make integration` with GCC
14.2.0 and gcovr 8.3 executed **828 of 847 instrumented lines (97.8%)**.
The README badge records this snapshot for v1.0.0. Each [CI run](https://github.com/nikunjtrehan/minic-compiler/actions/workflows/build.yml)
generates its own summary and a downloadable `coverage` artifact. Extract
it and open `index.html` for line-by-line results.

| Source | Executed | Instrumented | Uncovered lines |
|---|---:|---:|---|
| include/lexer.hpp | 2 | 2 | None |
| src/bytecode.cpp | 69 | 74 | 13–15, 23, 54 |
| src/lexer.cpp | 49 | 49 | None |
| src/main.cpp | 60 | 60 | None |
| src/optimizer.cpp | 79 | 80 | 48 |
| src/parser.cpp | 188 | 190 | 115, 221 |
| src/semantic.cpp | 157 | 159 | 104, 172 |
| src/tac.cpp | 147 | 151 | 29, 84, 142, 160 |
| src/vm.cpp | 77 | 82 | 14, 30, 49, 53, 66 |

The filters include only `src/` and `include/`. Headers without executable
lines contribute zero. The run reached 81 of 81 functions and 1,469 of
2,208 measured branches (66.5%). A line can execute while one of its
branches remains untested. GCC also counts some compiler-generated
branches. Coverage can change across compiler versions.

## Reproduce on Linux

Use a fresh checkout with GCC and matching gcov, GNU Make and Python 3.12.
A clean build avoids reusing objects built with other flags or accumulating
counts from earlier runs. Keep the virtual environment outside the source tree.

```sh
python3 -m venv ../minic-coverage-env
. ../minic-coverage-env/bin/activate
python -m pip install gcovr==8.3
make -j2 integration CXXFLAGS="-std=c++17 -g -O0 --coverage -fprofile-abs-path -Wall -Wextra -Wpedantic -Werror"
mkdir -p build/report
gcovr --filter src/ --filter include/ --txt build/report/coverage.txt --html-details build/report/index.html --print-summary
```

The host compiler's `-O0` keeps coverage locations easier to interpret.
The tests still exercise both MiniC optimization modes. See [correctness
checks](correctness.md) for expected results and remaining limits.
