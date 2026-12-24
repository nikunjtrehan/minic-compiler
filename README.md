# MiniC

[![Windows and Linux CI](https://github.com/nikunjtrehan/minic-compiler/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/nikunjtrehan/minic-compiler/actions/workflows/build.yml)
[![v1.0.0 line coverage 97.8%](https://img.shields.io/badge/v1.0.0_line_coverage-97.8%25-197552)](docs/coverage.md)
[![Latest release](https://img.shields.io/github/v/release/nikunjtrehan/minic-compiler)](https://github.com/nikunjtrehan/minic-compiler/releases/latest)
[![MIT license](https://img.shields.io/badge/license-MIT-3467af)](LICENSE)

A C++17 compiler and stack virtual machine for a small C-like language.
Inspect each stage, from the first token to the instructions the VM executes.

[Download for Windows or Linux](https://github.com/nikunjtrehan/minic-compiler/releases/latest) ·
[Language reference](docs/grammar.md) · [Compiler walkthrough](docs/guide.md) ·
[Benchmarks](docs/benchmarks.md)

![MiniC compiles 10 + 20, replaces it with print 30 and executes four bytecode instructions.](docs/demo.gif)

## Run your first program

Extract the [release archive](https://github.com/nikunjtrehan/minic-compiler/releases/latest)
for your platform and open the folder containing the executable and `examples/`.
The x86-64 builds target Windows with MSVC and Ubuntu 24.04 with its system C++ runtime.

| Platform | Command |
|---|---|
| Windows PowerShell | `.\minic.exe --run examples\control.mc` |
| Linux | `./minic --run examples/control.mc` |

[control.mc](examples/control.mc) calls a recursive factorial function.
You should see `1`, `2`, `6`, `24` and `120` on separate lines.
Replace `--run` with `--bytecode` to find the recursive call.

## How the compiler works

```mermaid
flowchart TD
    A["Source file"] --> B["Lexer · tokens"]
    B --> C["Recursive descent parser · syntax tree"]
    C --> D["Semantic analysis · scopes and types"]
    D --> E["Lowering · three-address code"]
    E -->|"-O0"| G["Assembler · stack bytecode"]
    E -->|"-O1"| F["Local optimizer"]
    F --> G
    G --> H["Virtual machine · call frames and output"]
```

[main.cpp](src/main.cpp) connects the stages. The [optimizer](src/optimizer.cpp)
works on three-address code, so both paths share one [assembler](src/bytecode.cpp)
and one [VM](src/vm.cpp).

## What can the optimizer remove?

In [sum.mc](examples/sum.mc), both operands are known at compile time.
From a Linux source build, compare the two listings.

```sh
./build/minic -O0 --tac examples/sum.mc
./build/minic -O1 --tac examples/sum.mc
```

| Before optimization | After optimization |
|---|---|
| `a#1 = 10` | |
| `b#2 = 20` | |
| `%t0 = a#1 + b#2` | |
| `print %t0` | `print 30` |
| `return 0` | `return 0` |

The optimized program prints the same value using four VM instructions
instead of twelve. In [effects.mc](examples/effects.mc), the assignment on
line 17 also produces an unused value. Removing it would hide division by
zero. Both modes must print `3`, `4`, `0` and `2` before reporting the error.

On [loop.mc](examples/loop.mc), `-O1` reduces executed instructions from
3,315 to 2,515 while preserving the result, 5,550. The recursive factorial
example has the same instruction count in both modes. See [all six
measurements](docs/benchmarks.md) for the method and limits.

## Build from source

### Linux

From the directory containing this README, use GCC with C++17 support and
GNU Make. Python 3.8+ is required only for the integration scripts.

    make -j2
    ./build/minic --run examples/control.mc
    ./build/minic -O1 --stats examples/loop.mc
    make test
    make integration

The factorial example prints 1, 2, 6, 24 and 120 on separate lines.
The loop prints 5550. Its statistics go to standard error.

### Windows PowerShell

Install Visual Studio Build Tools with Desktop development with C++,
the Windows SDK and CMake. Use Developer PowerShell in this directory.
CMake test builds require Python 3.8+ so integration tests cannot disappear
silently. For a compiler-only build, add -DBUILD_TESTING=OFF when configuring
and omit the CTest command. Use a recent CMake that recognizes your Visual Studio version.

    cmake -S . -B build-win -DBUILD_TESTING=ON
    cmake --build build-win --config Release
    ctest --test-dir build-win -C Release --output-on-failure
    .\build-win\Release\minic.exe --run examples\control.mc
    .\build-win\Release\minic.exe -O1 --stats examples\loop.mc

<details>
<summary>Alternative MinGW-w64 build (untested)</summary>

With a recent MinGW-w64 g++ on PATH, run these commands in PowerShell.

    $sources = (Get-ChildItem .\src\*.cpp).FullName
    g++ -std=c++17 -O2 -Wall -Wextra -Iinclude $sources -o minic.exe
    .\minic.exe --run examples\control.mc
    python tests\examples.py .\minic.exe

</details>

## Command reference

`minic [-O0|-O1] MODE FILE` defaults to `-O0`. The optimization level
affects `--tac`, `--quads`, `--bytecode`, `--run` and `--stats`.

| Mode | Output | Example input |
|---|---|---|
| `--tokens` | Lexemes with one-based source locations | `examples/sum.mc` |
| `--ast` | Indented syntax tree | `examples/control.mc` |
| `--symbols` | Declarations, scopes and types | `examples/scopes.mc` |
| `--check` | OK if syntax and semantics pass | `examples/branches.mc` |
| `--tac` | Three-address code | `examples/short_circuit.mc` |
| `--quads` | Tab-separated op, arg1, arg2, result | `examples/sum.mc` |
| `--bytecode` | Instructions and jump targets | `examples/control.mc` |
| `--run` | Program output | `examples/loop.mc` |
| `--stats` | Output plus generated size, steps, peak frames and result | `examples/loop.mc` |

Process exit codes are `0` for success, `1` for a compiler diagnostic,
`2` for a CLI or I/O error and `3` for a VM trap. Use `--stats` to see
the signed return value of `main` on stderr.

## Scope

Supports int and bool, nested blocks, arithmetic, comparisons, short-circuit
logic, conditionals, loops, break, continue, functions, recursion and print.
There are no pointers, arrays, structs, floating point, external libraries,
machine-code output or user-loaded bytecode. The CLI reports the first error.
Treat programs as trusted classroom input. The VM has resource budgets but
does not sandbox the compiler or its host process.

## Verification and development

- [Correctness checks](docs/correctness.md) cover arithmetic traps, stack
  limits, native builds and sanitizer runs.
- [Coverage](docs/coverage.md) lists unexecuted lines and reproduction steps.
- [Source review](docs/review.md) explains the invariants and known risks.
- [Contributing](CONTRIBUTING.md) describes the test and formatting conventions.
- [Changelog](CHANGELOG.md) records published versions.

Developed with AI assistance. Distributed under the [MIT license](LICENSE).
