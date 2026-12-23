"""Check MiniC using Python integers, including signed division and overflow."""
from pathlib import Path
from itertools import product
import subprocess
import sys
import tempfile

lo, hi = -(2**31), 2**31 - 1
values = [lo, -46341, -7, -1, 0, 1, 3, 46341, hi]


def expected(a, op, b):
    if op in "/%":
        if b == 0:
            return "division by zero" if op == "/" else "remainder by zero"
        # Python // rounds down. Compute a quotient rounded toward zero.
        q = abs(a) // abs(b)
        if (a < 0) != (b < 0):
            q = -q
        if not lo <= q <= hi:
            return "integer overflow"
        return q if op == "/" else a - q * b
    result = {"+": a + b, "-": a - b, "*": a * b}[op]
    return result if lo <= result <= hi else "integer overflow"


def expr(n):
    return "(-2147483647-1)" if n == lo else str(n)


exe = Path(sys.argv[1]).resolve()
checks = 0
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "arithmetic.mc"
    for a, op, b in product(values, "+-*/%", values):
        source = (f"int main(){{int a={expr(a)};int b={expr(b)};print(7);\n"
                  f"int c=a{op}b;print(c);return c;}}")
        path.write_text(source, encoding="ascii")
        answer = expected(a, op, b)
        for level in ("-O0", "-O1"):
            run = subprocess.run([str(exe), level, "--stats", str(path)],
                                 capture_output=True, text=True, timeout=5)
            if isinstance(answer, int):
                ok = (run.returncode == 0 and run.stdout == f"7\n{answer}\n"
                      and run.stderr.endswith(f" result={answer}\n"))
            else:
                ok = (run.returncode == 3 and run.stdout == "7\n"
                      and run.stderr == f"{path}:2:8: runtime error: {answer}\n")
            if not ok:
                raise SystemExit(f"{source} {level}: expected {answer}, got {run}")
            checks += 1
print(f"{checks} arithmetic checks passed")
