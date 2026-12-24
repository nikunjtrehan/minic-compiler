# Changelog

## v1.0.0 · 24 December 2026

First packaged release of MiniC for x86-64 Linux and Windows.

- Compile a C-like language with scoped integers and booleans, functions,
  recursion, conditional branches, loops and short-circuit evaluation.
- Inspect tokens, the syntax tree, symbols, three-address code, quadruples
  and stack bytecode from the command line.
- Use `-O1` for local propagation, folding, algebraic simplification and
  dead code elimination. Checked arithmetic preserves runtime diagnostics.
- Run examples with `--stats` to compare VM instruction counts, peak call
  depth and the result of `main`.
- Build and test with CMake on Windows and Linux. The repository includes
  a language reference, worked examples and reproducible coverage instructions.

The binary archives include example programs. Extract one, open its folder
and run `./minic --run examples/control.mc` on Linux or
`.\minic.exe --run examples\control.mc` in Windows PowerShell.
The last line should be `120`. Use only trusted MiniC input.
