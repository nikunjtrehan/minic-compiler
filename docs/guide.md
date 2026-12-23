# 1. From source text to tokens

Start with the second line in examples/sum.mc. Four leading spaces put int at column 5.
The expected tokens are keyword int, identifier a, operator =, integer 10 and punctuation ;.
The lexer stores each token's starting position before consuming its characters.
Columns count bytes from 1, with a tab counting as one byte. CRLF counts as one newline.

Why scan the entire name before checking the keyword table? In int2, the prefix int
belongs to a longer identifier. Similarly, checking <= before < prevents a comparison
from turning into two tokens. The lexer recognizes comments before division.

Try changing 10 to 10abc. That is a lexical error. Then try replacing 10 with 10 +.
Tokenization should succeed in the second case. The parser will be responsible for
detecting the missing operand. The End token lets the parser detect incomplete input.

For n source bytes the scan takes O(n) time with a fixed keyword set. Tokens own
their text so the caller can safely release the source buffer after scanning.

# 2. From tokens to an abstract syntax tree

Run build/minic --ast examples/control.mc after make test. Start at the
second Return inside factorial. Its expression is n * factorial(n - 1).
The multiplication has two children, a Name and a Call. The Call has one
argument, a subtraction. Parentheses and semicolons have already served
their purpose. The tree preserves the grouping without storing those tokens.

Trace 10 - 3 - 2 * 4 in src/parser.cpp. The first minus has precedence 5.
Its right operand accepts only operators at precedence 6 or above. The next
minus therefore stays outside, leaving (10 - 3) as the left subtree.
Multiplication has precedence 6, so the second right operand absorbs 2 * 4.
Evaluating the resulting tree by hand gives 7 - 8 = -1. Compare the exact
tree with tests/parser_tests.cpp.

Each function stores parameters in order followed by the body. Each For
stores four children in order: initializer, condition, update and body.
An omitted clause has an Empty node so indices never shift. A later code
generator can send continue to the update in a for loop and to the test
in a while loop. The parser preserves this distinction.

Try deleting the 1 in return n * factorial(n - 1). The lexer accepts the
remaining tokens. The parser expects an operand and finds a closing
parenthesis instead. Replacing n with a misspelled name is different.
The syntax remains valid and a symbol lookup must catch the mistake.

# 3. How the compiler tells two variables named x apart

Run build/minic --symbols examples/scopes.mc. Read each row as a declaration.
The id identifies a declaration across the entire program. The scope number
identifies the region where it was declared. Two sibling blocks can have
the same nesting depth and still get different scope numbers.

    id scope role type name location
    0 0 function int main() 1:5
    1 0 function bool positive(int) 11:6
    2 1 local int x 2:9
    3 2 local bool x 4:14
    4 3 parameter int value 11:19

Why is positive listed before x? The first pass registers all function
signatures. That lets main call positive before its definition and also
allows two functions to call each other. The second pass walks each body
using a stack of hash maps. Lookup starts at the innermost scope and works
outwards. A lookup visits at most one map per enclosing scope.

Trace line 4. While checking positive(x), the new x has not entered the
map yet. The argument therefore uses id 2, an int. The call returns bool,
which matches the new variable's type. Only then does the analyzer add
id 3. The first print reads id 3. After the closing brace, the second
print reads id 2 again. The two prints
show true and 7 in that order.

A symbol id stays in the annotated tree after a scope is popped. This lets
later stages distinguish both variables without searching the maps again.
A recursive function also needs separate storage for each active call.
A single symbol id can identify a parameter declared once in the source
while several stack frames hold different values for it.

Try changing the inner declaration to int x = positive(x). The parser
still accepts the syntax, but --check reports expected int, got bool at
the call site. This is a useful way to demonstrate the phase boundary.

# 4. Three-address code and quadruples

Use examples/sum.mc with --quads. The first assignment is (=, 10, blank,
a#1). The destination goes in result even though the second argument is
empty. The addition is (+, a#1, b#2, %t0). The suffix is a symbol ID.
The temporary is private to this function. The print row carries the type
in arg2 because the backend must distinguish true from the integer 1.

In src/tac.cpp, branch receives a true label and a false label. For A && B,
A can jump directly to false or continue to B. For A || B, A can jump
directly to true or continue to B. Swapping destinations implements logical
negation in condition position. Computing both operands before branching
would incorrectly run noisy() in examples/short_circuit.mc. In value
position the two paths store true or false into the same temporary before
joining. Optimizers must respect both definitions.

Use --quads on examples/control.mc. The if row reads arg1 and branches
to result when true. A goto row needs only result. Label rows mark
destinations. A for-loop continue targets the update, while break leaves
the loop. A stack of target pairs keeps nested loops independent.

# 5. Bytecode and calls

In src/bytecode.cpp, encode assigns each variable or temporary a numeric
slot, starting with parameters. Names can repeat in different functions.
Labels generate no instructions, so a TAC row number cannot serve as a
bytecode address. The encoder records the current instruction count at
each label and patches jumps after all targets are known.

Run --bytecode on examples/sum.mc. Instructions 0 through 3 initialize
slots 0 and 1. Instructions 4 and 5 load slots 0 and 1, pushing 10 and 20. ADD pops the right
operand first and pushes 30. STORE 2 saves this value. LOAD 2 and PRINT_INT
print it. PUSH 0 and RETURN make zero the function result. Reversing the
pop order would pass this example but fail subtraction and division.

For add(id(1), id(2)), src/tac.cpp computes both inner calls in order
before emitting the two param rows for add. That keeps the arguments
together. src/vm.cpp uses an explicit vector of frames. Each frame holds
a function pointer, the next instruction index and the base of its slots.
The arguments are already at the top of the data stack, so enter can
reuse them as the first slots. A frame stores an index rather than a
pointer into the data vector because growing a vector can move its storage.

Consider factorial(3). The three active factorial calls read the same
parameter slot number relative to three distinct bases. They see 3, 2 and
1. Each return discards the callee's data, pushes one result and resumes
after CALL. Without separate bases the innermost call would overwrite n
for its callers. The native C++ function execute never calls itself.

The VM defaults to 4,096 active frames, ten million executed instructions
and a frame allocation budget of 4,194,304 32-bit words (16 MiB).
These are explicit teaching-program resource policies, separate from
native stack limits. Operand pushes and metadata also use memory. A tight
loop reaches the instruction budget even with a single frame. An endless
recursive call reaches the frame budget first. The executor consumes
internal compiler-generated instructions. It has no external bytecode
loader or verifier for arbitrary instruction streams.

The arithmetic routine widens operands before computing. Multiplying two
signed 32-bit values fits a signed 64-bit intermediate. Checking the result
before narrowing catches overflow. Checking only after an overflowing
signed C++ multiplication would already be too late.

# 6. Proving an optimization is safe

Run these on examples/sum.mc, starting in the repository root.

    ./build/minic -O0 --tac examples/sum.mc
    ./build/minic -O1 --tac examples/sum.mc

Before optimization the program assigns 10 and 20 to two locals, adds
them, prints the temporary and returns zero. After optimization only
print 30 and return 0 remain. Follow src/optimizer.cpp in this order.

1. propagate remembers literal assignments. It replaces a read only with
   a known constant. It never substitutes the destination. When a later
   write supplies an unknown value, erase the previous fact. Keeping it
   would return 7 for a function that first sets x to 7 and then assigns
   a parameter to x.
2. simplify uses the same checked arithmetic as the VM. It replaces a
   successful calculation with a literal assignment. It leaves a faulting
   operation intact. A compiler that throws while folding 1 / 0 in the
   right operand of false && (1 / 0 == 0) would reject a valid program.
3. Algebraic identities preserve the value of an unknown operand. Adding
   zero or dividing by one is safe. Replacing x / x with 1 fails at zero.
   Replacing a multiplication by zero is safe here because calls and
   possibly faulting operands have already been emitted as separate rows.
4. removeDeadStores counts reads in the whole function. Scanning backwards,
   a write can be unused globally or overwritten before the next read in
   the same straight-line block. Only copies, comparisons and Boolean
   negation can be deleted this way. Removing a row removes its reads,
   which can make an earlier copy unused too. A single reverse pass can
   leave harmless dead rows. That trade-off keeps the analysis small.
5. Both scans forget local facts at labels and branches. In a loop a value
   entering the first iteration can change before the second. Assuming that
   the first counter value always holds would break the loop. The global
   read count is conservative across control flow. It can retain extra
   stores but cannot erase a value solely because its use appears earlier
   on a back edge.

The short version of the proof is that every substitution uses an exact
value on the current path, and every removed instruction has neither
observable effects nor a needed destination. Calls cannot modify the
caller's variables because arguments are passed by value and MiniC has no
globals or pointers. Adding either would require revisiting the analysis.

# 7. Source map and failure paths

| Where to look | Decision to follow | Failure prevented |
|---|---|---|
| src/main.cpp, main and inspect | Validate mode and arguments, stop at the requested phase, separate program output from diagnostics | Mistaking an invalid source file for a VM failure |
| src/lexer.cpp, lex | Consume comments before slash, pairs before single operators, track CRLF once | Incorrect division tokens, split comparisons or shifted lines |
| src/parser.cpp, program, typed, function, block | Require definitions, typed names, braces and a final End token | Ignoring trailing junk or an incomplete body |
| src/parser.cpp, statement, header, terminated | Distinguish control bodies from semicolon-terminated forms, bind else to the closest if | Skipped updates or an else attached to the wrong branch |
| src/parser.cpp, prefix, expression, call | Separate unary signs, groups and arguments from binary precedence | Wrong grouping of subtraction or unary minus |
| src/parser.cpp, Node::add and printTree | Bound actual height, print siblings in source order | Tall combined trees or reversed output |
| src/semantic.cpp, declare, resolve, run | Register signatures, check main, resolve innermost declarations | Leaking a local or rejecting a forward call |
| src/semantic.cpp, expression, require | Check literal range, operator types and argument lists | Silent bool-to-int conversions |
| src/semantic.cpp, statement, sequence | Check all paths, even unreachable statements, and track loop depth | A misplaced break or a missing return |
| src/tac.cpp, value, branch, statement | Generate temporaries, calls, default values, branch labels and loop destinations | Duplicate evaluations and stale locals |
| src/optimizer.cpp, propagate and removeDeadStores | Keep only guaranteed constants, retain calls and traps | Miscompilation at joins or missing errors |
| src/bytecode.cpp, encode and assemble | Resolve functions first, then slots and jump targets | Wrong address after expanding a TAC row |
| src/vm.cpp, execute and calculate | Use explicit frames, checked operators and bounded execution | Overwritten recursive locals, undefined signed arithmetic or endless execution |

To practice, change one example at a time. Predict the first failing phase,
the expected location and whether earlier prints survive. Compare --tokens,
--ast, --check and --run to locate the first difference. Keep the original
program as a regression case before editing the compiler.
