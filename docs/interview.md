# Interview practice

## Five-minute demonstration

Start with a working build. On Windows substitute the path to minic.exe.
Explain each result before showing it. Leave the deliberate error for last.

1. Run ./build/minic --ast examples/control.mc. Point to the base case
   and the recursive call. Explain why the multiplication waits for the call.
2. Run ./build/minic --symbols examples/scopes.mc. The two x declarations
   have different IDs. Predict true and 7, then confirm with --run.
3. Run ./build/minic --quads examples/sum.mc and then add -O1 before
   --quads. Explain where the assignments went and why print remains.
4. Run ./build/minic -O0 --stats examples/loop.mc and repeat with -O1.
   The return value and printed answer stay at 5550. Explain the
   difference between generated instructions and executed steps.
5. Run ./build/minic -O1 --run examples/effects.mc. The calls that would
   print 91 and 92 never execute. The unused division must still trap.
   Explain why treating every unused destination as dead would be wrong.

## Questions to answer without opening the code

**Why a compiler if the VM interprets the final instructions?** The compiler
translates source into a separate instruction stream. The VM executes that
stream without walking the source tree. A tree interpreter could be shorter,
but bytecode gives us concrete jump targets and instruction counts.

**Why recursive descent instead of SLR?** MiniC has a small grammar. A
procedure for each statement and precedence climbing for expressions make
the code easy to inspect. A table generator makes more sense if supporting
many changing grammars is the main goal. This implementation has no LR
item sets and makes no claim to accept all C syntax.

**What does a quadruple for a jump look like?** For goto L3, op is goto,
both arguments are empty and the result is L3. For if x goto L3, op is if,
arg1 holds x and result holds L3. For x = y, op is =, arg1 is y and the
result is x. The result column can hold a target as well as a destination.

**Why collect all function signatures first?** An earlier function may call
one declared later. Collecting types alone is sufficient to validate a call.
A second pass checks bodies and creates scopes. Mutual recursion works.

**Why use two depth checks?** Parentheses create parser work without growing
the tree. Repeated left-associative operators can grow the tree without
the same recursion. Describe the 512 KiB failure from correctness.md,
the shorter-lived header temporaries and the tests after the fix. The
numbers are tested policy choices, not a proof for every compiler or OS.

**What is the return address?** The caller's saved instruction index already
points to the next instruction when CALL executes. RETURN removes the
callee's slots and leaves its result for the caller. A shared local array
without separate bases breaks recursion.

**Why clear facts at labels?** A different predecessor might have assigned
a different value. A more precise approach builds a control-flow graph and
keeps only facts valid on all incoming paths. This project chooses a local
pass and accepts missed optimization opportunities.

**What if a discarded expression calls a function?** A function can print,
trap or loop. The pass preserves the call regardless of the result's uses.
The same caution applies to operations like division that can fault.

**How was correctness measured?** The VM suite checks both modes against
independent expected values. The Python arithmetic oracle uses unbounded
Python integers and explicit truncation toward zero. CLI examples verify
output, exit status, diagnostics and reported instruction counts. Tests
give evidence for named inputs. They cannot establish universal equivalence.

**What would you improve next?** Start with one limitation and one test.
For instance, recover after a missing semicolon and verify that two
independent syntax errors generate two accurate diagnostics. Today the
parser stops at the first error.

## Study checkpoints

- Draw the tree for 10 - 3 - 2 * 4, then derive the quadruples by hand.
- Modify examples/scopes.mc so the inner variable has the wrong type.
  Predict why the syntax tree still prints.
- Change the loop in examples/loop.mc to 10 iterations. The answer should
  be 105. Compare the two execution counts and explain the difference.
- Raise the factorial input to 13. Explain why signed 32-bit arithmetic
  traps while 12 factorial fits.
- Add a regression test of your own before changing an optimization.
  Be ready to distinguish the code you personally modified and tested
  from the implementation produced with AI assistance.
