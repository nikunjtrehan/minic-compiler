# MiniC syntax

EBNF uses braces for repetition, brackets for optional parts and quotes for
literal tokens. The lexer ignores whitespace and non-nested comments.

    program     = function { function } EOF
    function    = type id "(" [ param { "," param } ] ")" block
    param       = type id
    type        = "int" | "bool"
    block       = "{" { declaration | statement } "}"
    declaration = type id [ "=" expression ] ";"
    statement   = block | ";" | simple ";"
                | "if" "(" expression ")" statement [ "else" statement ]
                | "while" "(" expression ")" statement
                | "for" "(" (declaration | [ simple ] ";")
                    [ expression ] ";" [ simple ] ")" statement
                | "break" ";" | "continue" ";"
                | "print" "(" expression ")" ";" | "return" expression ";"
    simple      = id "=" expression | call
    call        = id "(" [ expression { "," expression } ] ")"
    expression  = conjunction { "||" conjunction }
    conjunction = equality { "&&" equality }
    equality    = comparison { ("==" | "!=") comparison }
    comparison  = sum { ("<" | "<=" | ">" | ">=") sum }
    sum         = product { ("+" | "-") product }
    product     = unary { ("*" | "/" | "%") unary }
    unary       = ("!" | "-" | "+") unary | primary
    primary     = integer | "true" | "false" | id | call | "(" expression ")"

Names start with an ASCII letter or underscore and can also contain digits
after the first character. Integers are decimal digit sequences. All binary
operators associate left. An else belongs to the nearest unmatched if.
Use i = i + 1 for updates. Assignment is a statement, so a = b = 3 is
invalid. A declaration in a conditional body needs braces. For a missing
loop condition the intended meaning is true. There are no globals.

The parser limits syntactic nesting and operator chains to protect recursive
traversals. It reports the first error with one-based line and column numbers.
Name resolution, type checks, loop context and return checks belong to the
next compiler phase.

## Static semantics

A program defines exactly one int main() with no parameters. Functions may
call later functions or themselves. All parameters are passed by value.
Arguments must match the declared count, order and types. A function call
used as a statement discards the result.

Parameters and the outer function body share one scope. A braced block or
for statement introduces a child scope. Local names become visible after
their initializer, through the end of that scope. The nearest declaration
wins, including when it hides a function. Redeclaring a name in the same
scope is an error. A declaration without an initializer specifies a default
of 0 for int or false for bool. Code generation must emit that initialization
each time the declaration runs.

There are no implicit conversions. Arithmetic, unary signs and ordering
require int. Ordering produces bool. Equality compares two values of the
same type and produces bool. Logical operators and conditions require bool.
Both operands are type checked even when short-circuit evaluation would
skip one at runtime. Print accepts either type. Decimal literals range from
0 to 2147483647. A sign is a separate operator, so write -2147483647 - 1
to express the smallest signed 32-bit value.

Break and continue must be inside a loop. Return expressions must match
the function result type. A return, a block that guarantees a return, or
an if whose two branches guarantee a return satisfies the return check.
The analysis assumes loops can exit, even when the condition is literally
true. Include a return after such loops. Unreachable code is still checked.

## Execution rules

Expressions and arguments evaluate from left to right. Logical AND and OR
skip an unnecessary right operand. A for loop continues at its update.
A while loop continues at its test. A missing for test means true.
Each call gets fresh slots and receives copies of arguments. The VM returns
the signed result of main to the host API. The CLI uses its own success
status so negative and large MiniC results are never silently truncated.

Integers are signed 32-bit. Overflow traps, including negating the minimum
integer. Division truncates toward zero and remainder has the dividend's
sign when nonzero. Both division and remainder trap for a zero divisor or
the pair INT32_MIN and -1, whose quotient cannot fit. Printing writes one
line containing a decimal integer or true/false. Runtime errors preserve
earlier output and report the source position of the offending operator.

## Optimization contract

For executions within the VM resource budgets, -O0 and -O1 must produce
the same ordered output, signed main result or first runtime fault and
its source position. Static errors are checked before optimization, even
in unreachable code. Resource counters measure physical instructions and
slots, so a program right at a resource limit can exhaust one build sooner.
-O0 is the default. Optimization never assumes that an unused call is pure
or that arithmetic on an unknown input cannot trap.
