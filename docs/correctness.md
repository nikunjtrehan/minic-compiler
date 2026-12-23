# Correctness review

## Parser and tree height

A parser call and a tree edge measure different things. In src/parser.cpp,
checkDepth bounds the statement and expression counters separately at 128. A string of opening parentheses
can grow the call stack before a single node exists. A chain of additions
does the reverse. Each iteration can attach an already tall left operand
without making a deeper call. Parenthesized groups can combine these effects.

Node::add checks the child height before attachment. A leaf has height 0.
Every accepted parent has height at most 256 edges including the program,
function and block nodes. A child of height 256 would make its parent at
least 257, so the check rejects that edge. Keeping the maximum of the old
height and one plus the child's height costs constant time per edge.
Recounting descendants after each addition could take quadratic time.
The parser builds children before attaching them. Later passes annotate
the tree without changing its shape. If a future pass rewrites the tree,
it must rebuild affected nodes or recompute heights.

The parser tests check 128 and 129 parentheses, heights 256 and 257,
and three groups of 100 additions. These are implementation limits.
They bound recursive work, without claiming that every platform provides
the same stack space.

## Following a loop by hand

In src/tac.cpp, Builder::statement gives a for loop a separate update label.
Using the condition label directly for continue would skip i = i + 1.
In examples/effects.mc the counter would stay at 1 forever. A while loop
has no separate update and can reuse the test label. Nested loops need the
nearest pair of targets, so Builder saves and restores them on a stack.

## Independent expected results for the VM and optimizer

Use examples/effects.mc for both optimization modes with a bounded run.
These expectations are checked by tests/examples.py.

1. The first two calls are skipped. Neither 91 nor 92 should be printed.
2. The third call prints 3 exactly once and returns true. The branch prints 4.
3. The loop prints 0 and 2. At 1 the update still executes. At 3 break skips it.
4. With i equal to 3, division on line 17, column 17 must report division
   by zero after the four printed lines. No successful return is possible.

An optimizer may delete the unused store, but it must preserve the division
unless it proves that evaluating it is safe. It must also preserve the
observable print in mark. Comparing the two modes alone would miss a shared
bug. Check the exact output, error kind and location in each mode separately.

## Review questions for each change

- What input reaches this branch and what must hold when it exits?
- Which simpler implementation was considered? Give an input where it fails,
  or use it if it behaves correctly and is easier to explain.
- Which test would fail if this check or instruction disappeared?
- Which evidence comes from a real run and which behavior is still pending?

## Testing the stack assumptions

Run from the repository root with Python 3.8 or newer.

    python3 tests/depth.py build/minic
    python3 tests/stack_profile.py > build/stack-report.txt 2>&1

On Windows pass the compiled minic.exe path to depth.py. CTest runs it
when Python is present. The second script requires Linux and GCC.

The original 19 cases exercise parentheses, unary chains, nested calls, statements
with nested expressions, tall trees, wide blocks and cleanup on errors.
Each runs in its own process for --ast, --check and --tac. A crash,
unexpected exit, missing output or timeout fails the check.

With 124 nested for loops and 128 calls in a return expression the longest
path also has four fixed edges. They connect the program to its function,
the function to its block, the last loop to its return and the innermost
call to its literal. The total is 256. One more loop exceeds the tree
limit even though neither parser counter exceeds 128.

GCC .su reports describe individual functions. A frame estimate cannot
capture a whole call chain. The separate sweep runs real processes at
budgets from 512 KiB to 8 MiB in two builds. A pass means these inputs
worked under that configuration. It cannot establish the precise peak
or prove a portable safe maximum. Record flags, host, budgets, failures
and skipped configurations. Investigate failures before choosing limits.

The tree printer pushes sibling pointers in reverse order so the left
child prints first. This trades recursive printing for heap storage for
pending siblings. The tree must stay alive and unchanged during printing.
Parsing, analysis, TAC generation and tree destruction still use the
native stack. The VM keeps call frames separately.

### Measured regression on 22 December 2026

Host: x86-64 Linux 6.18.64, glibc 2.41, GCC 14.2.0. The original soft
stack limit was 8 MiB. tests/stack_profile.py compiled the C++ compiler
with -std=c++17 -g -fstack-usage at GCC -O0 and -O2. These flags affect
the host executable, independently of optimizations on MiniC programs.

Before the fix, 6 of 57 checks failed with signal 11 at 512 KiB in the
GCC -O0 build. Both loop-call inputs (124 and 125 loops, each with 128
nested calls) crashed in all three modes. The remaining nine configurations
passed. GCC reported a 1,840-byte statement frame and a 1,344-byte forLoop
frame. Both remained active while parsing each nested body. At 124 levels
those frames alone account for about 386 KiB, before the nested calls.

Parser::header now completes the header before descending. The recursive
statement frame is 672 bytes in the same GCC -O0 build. The header's
temporary nodes leave the native stack before the next nested statement.
This preserves the accepted grammar while reducing overlapping lifetimes.

After the fix all 57 checks passed at each of 512, 1024, 2048, 4096 and
8192 KiB for each build (570 checks, no skipped budgets). Retain 128 as
a syntax budget per recursive path and 256 as a separate tree budget for
the combined statement and expression paths. These policy limits accept
the documented mixed example while bounding later walks. Target at least
1 MiB for these Linux builds, leaving a factor of two over the smallest
passing test budget. This is an engineering margin for tested cases.
Other inputs, compiler versions, OSes and instrumentation can change stack
use. Windows and sanitizer builds were not part of this measurement.

### Backend verification on 22 December 2026

The compiler with bytecode and VM linked passed the same 570 depth checks.
All 24 VM cases passed with warnings treated as errors and separately under
AddressSanitizer and UndefinedBehaviorSanitizer (leak checking disabled).
The countdown test requires exactly 2,002 frames including main. It returned
7 at that budget and trapped at 2,001. tests/examples.py verified output,
exit status and diagnostics of five examples, including the line 17 trap.
These checks exercise the original unoptimized MiniC pipeline. Optimizer
equivalence remains a separate release check. CMake, GitHub Actions and
Windows were not exercised in this Linux run.

### Optimizer verification on 23 December 2026

The VM suite ran 39 programs or resource scenarios in each mode, 78 checks
total. All passed, including a separate GCC AddressSanitizer and
UndefinedBehaviorSanitizer build with leak detection disabled. Eight
structural checks inspect the optimized IR. Six successful CLI examples
and one deliberate trap were checked against expected observations.
The arithmetic checks use a separate oracle.
tests/arithmetic.py checks nine values paired with each other for five
operations in both modes, 810 executions. Python integers provide the
reference result, including the specified signed quotient and remainder.
The tests check preceding output and exact fault location on failure.

The depth script passed 57 checks. The Linux stack profile repeated them
at five budgets with both GCC builds and passed all 570. These front-end
tests use the default MiniC mode. See benchmarks.md for the separate
MiniC optimization measurements. No Windows, CMake, remote CI or leak
check result is claimed.

## Public build verification on 23 December 2026

[Run 1](https://github.com/nikunjtrehan/minic-compiler/actions/runs/51282506964)
exposed a CMake parse error. The closing command in CMakeLists.txt lacked
parentheses. Make did not read that file and passed independently. Restoring
`endif()` let CMake configure both branches of BUILD_TESTING. The workflow
now also builds the compiler alone and checks control.mc. A separate
negative check disables Python discovery and requires test configuration
to fail for that reason, so missing integration suites cannot go unnoticed.

[Run 2](https://github.com/nikunjtrehan/minic-compiler/actions/runs/51282752911) tested
[64fb504](https://github.com/nikunjtrehan/minic-compiler/commit/64fb5040b85f21bef8ee6ce097fb13f3799dd5b6).
All five jobs passed.

| Environment | Checks | Result |
|---|---|---|
| Windows, MSVC 19.52, Visual Studio 2026 | CTest Debug and Release | 9 of 9 in each build |
| Linux, GCC 15.2 | CTest Debug and Release | 9 of 9 in each build |
| Linux, GCC 15.2 | Make integration with -O2 and warnings as errors | Passed |
| Linux, GCC 15.2 | 66 depth probes at five stack budgets, two host optimization levels | 660 passed, no budgets skipped |
| Linux, Clang 21.1.8 | Debug CTest with ASan, leak detection and UBSan | 9 of 9 passed |

Each regular CTest configuration ran 86 VM checks, 810 arithmetic oracle
cases, 43 semantic checks and 66 depth probes, alongside the lexer, parser,
TAC, optimizer and CLI tests. These counts overlap with the Make run.
The Windows jobs skipped the Linux-only /dev/full test. On Linux, redirecting
a short print to /dev/full produced the expected I/O diagnostic and status
2 in both MiniC modes. A stream can buffer its last write, so the driver
flushes stdout before reporting normal completion.

The expanded depth suite adds 124 and 125 nested braced blocks combined
with 128 calls. A third case leaves a long addition chain live at a syntax
error inside a deeply nested call, exercising cleanup. The GCC sweep used
512, 1024, 2048, 4096 and 8192 KiB at -O0 and -O2 on x86-64 Linux.
Windows ran the ordinary depth suite with its default process stack.
The measurements apply to these programs and toolchains. MinGW and other
stack budgets remain unverified.
