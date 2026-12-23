# MiniC source review, 23 December 2026

This is a static reading of the release snapshot at 0903511. The
ranges cover whole files, including comments and blank lines, before
the follow-up changes. See [the CI results](https://github.com/nikunjtrehan/minic-compiler/actions/runs/51282752911)
and [correctness.md](correctness.md) for the subsequent build and regression checks.

## What must remain true

| Implementation | Invariant | Failure if omitted |
|---|---|---|
| lexer.cpp, lex | Take the position before consuming a token, check comments and pairs first, and always advance or throw. | A bare ampersand could stall scanning or a CRLF could shift a diagnostic. |
| parser.cpp, expression and prefix | The right side of a binary operator must bind more tightly. Grouping restarts at the lowest precedence. | 8 - 3 - 1 would give 6 instead of 4. |
| parser.cpp, statement and Node::add | Check recursive paths and actual height independently. Retain child order, including empty for clauses. | A chain can be tall with shallow parser recursion. An omitted initializer could move the update into the wrong slot. |
| semantic.cpp, run, resolve and statement | Freeze function signatures before bodies. Use the nearest symbol index and declare a local after its initializer. Check unreachable statements too. | Mutual recursion could fail or an inner x could read itself before initialization. |
| tac.cpp, branch, value and statement | Preserve left-to-right effects and keep a loop's targets until its body is complete. Emit outer params together. | Eager OR would print 99 in short_circuit.mc. A for continue aimed at the test could loop forever. |
| optimizer.cpp, propagate and removeDeadStores | Carry only exact literals inside a straight-line block. Preserve calls and arithmetic that could trap. Count reads across back edges. | Deleting an unused division loses the first runtime error in effects.mc. |
| bytecode.cpp, encode and assemble | Number parameters first and patch jumps using final instruction addresses. | A single TAC row can expand to several instructions, so jumping to its row number can land inside a calculation. |
| vm.cpp, execute and calculate | Index frames by base, pop right before left and check widened results. Never use a frame reference after growing the call vector. | Recursion could corrupt the caller, reverse division or use a dangling reference. |
| main.cpp, main and inspect | Validate arguments before indexing, select one mode, distinguish compile, runtime and I/O errors. | A valid program could report success despite losing its redirected output. |

## Findings and regression checks

1. On a normal return the old driver never checked the final stdout flush.
   A buffered print can appear successful until the buffer drains. The
   updated driver checks at the boundary rather than flushing every line.
   On Linux, tests/examples.py sends a short successful run to /dev/full
   and expects status 2 with a write diagnostic in each mode. This check
   concerns normal completion. A program that traps keeps its trap status.
2. The previous CMake test configuration could silently drop all Python
   suites. Require Python when BUILD_TESTING is enabled. CI configures a
   negative case with Python discovery disabled. A compiler-only build
   remains available. Check inspection output, status and stderr together
   in examples.py, so output alone cannot establish success.
3. The old depth sweep combined calls with for bodies and grouping with
   blocks. It missed blocks combined with nested calls and malformed
   input with a live 250-addition subtree. The new cases exercise both
   paths in subprocesses. Investigate crashes before changing thresholds.
4. A two-instruction return should finish at budget two and fail at one.
   Another test calls f(1), then f(2), then divides by zero at column 55.
   A subsequent f(3) must never print. A third case takes both paths of
   a short-circuit expression and checks each printed side effect.
5. The original workflow exercised only Ubuntu. The new matrix runs
   Debug and Release on Windows and Linux. All four configurations passed
   at 64fb504 after correcting the closing endif() in CMakeLists.txt.
   The compiler-only configuration also built and checked control.mc.

The VM expects bytecode generated from an analyzed tree. It does not
validate arbitrary bytecode. Native parsing, semantic walks, lowering and
destruction still depend on the host stack. Extremely wide inputs can run
out of memory. Physical step and slot limits can diverge across optimized
and unoptimized builds as described in grammar.md. No general safety or
equivalence proof follows from these tests.

## Files read in the baseline

| File | Lines |
|---|---:|
| .github/workflows/build.yml | 1–12 |
| .gitignore | 1–5 |
| CMakeLists.txt | 1–47 |
| Makefile | 1–37 |
| README.md | 1–76 |
| docs/benchmarks.md | 1–29 |
| docs/correctness.md | 1–150 |
| docs/grammar.md | 1–95 |
| docs/guide.md | 1–209 |
| docs/interview.md | 1–85 |
| examples/branches.mc | 1–11 |
| examples/control.mc | 1–12 |
| examples/effects.mc | 1–19 |
| examples/loop.mc | 1–9 |
| examples/scopes.mc | 1–13 |
| examples/short_circuit.mc | 1–17 |
| examples/sum.mc | 1–6 |
| include/lexer.hpp | 1–24 |
| include/optimizer.hpp | 1–7 |
| include/parser.hpp | 1–29 |
| include/semantic.hpp | 1–21 |
| include/tac.hpp | 1–19 |
| include/vm.hpp | 1–37 |
| src/bytecode.cpp | 1–108 |
| src/lexer.cpp | 1–69 |
| src/main.cpp | 1–76 |
| src/optimizer.cpp | 1–115 |
| src/parser.cpp | 1–247 |
| src/semantic.cpp | 1–222 |
| src/tac.cpp | 1–189 |
| src/vm.cpp | 1–105 |
| tests/arithmetic.py | 1–52 |
| tests/depth.py | 1–75 |
| tests/examples.py | 1–59 |
| tests/lexer_tests.cpp | 1–36 |
| tests/optimizer_tests.cpp | 1–30 |
| tests/parser_tests.cpp | 1–90 |
| tests/semantic_tests.cpp | 1–92 |
| tests/stack_profile.py | 1–65 |
| tests/tac_tests.cpp | 1–60 |
| tests/vm_tests.cpp | 1–89 |
