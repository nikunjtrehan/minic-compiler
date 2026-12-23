# MiniC instruction counts

Measured on 23 December 2026 with the same GCC 14.2 Linux host executable
for both MiniC modes. Run python3 tests/examples.py build/minic from the
project root. The script checks each output, signed result and peak frame
count, independently counts disassembled instructions and emits this table.

| Program | Generated O0 | Generated O1 | Executed O0 | Executed O1 |
|---|---:|---:|---:|---:|
| sum | 12 | 4 | 12 | 4 |
| loop | 42 | 34 | 3315 | 2515 |
| branches | 32 | 30 | 38 | 36 |
| control | 53 | 53 | 396 | 396 |
| scopes | 19 | 17 | 19 | 17 |
| short_circuit | 83 | 83 | 172 | 172 |

Generated size counts every bytecode instruction in all functions once.
Executed steps count instructions actually dispatched, including calls,
returns, jumps and repeated loop iterations. Neither measure is elapsed time.

In loop.mc, 2 * 3 becomes 6 and i * 1 becomes a copy. Removing redundant
work saves eight instructions per iteration across 100 iterations. The VM
performs 800 fewer steps, a 24.13% reduction from 3,315. The independent
answer is the sum of 0 through 99 plus 100 times 6, or 5,550.

The sum example is especially favorable because every operand is known.
The recursive factorial and short-circuit examples show no reduction. The
optimizer does not inline functions or eliminate branches. No percentage
here should be generalized to other programs or presented as a speedup.
