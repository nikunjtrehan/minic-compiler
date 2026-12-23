"""Exercise compiler depth limits in isolated CLI processes. Python 3.8+."""
from pathlib import Path
import subprocess
import sys
import tempfile


def cases():
    def program(expr):
        return "int main(){return " + expr + ";}"

    def grouped(depth):
        return "(" * depth + "1" + ")" * depth

    identity = "int id(int x){return x;}"
    for n in (127, 128, 129):
        expected = "syntax nesting limit" if n > 128 else ""
        yield f"group-{n}", program(grouped(n)), expected
        yield f"unary-{n}", program("-" * n + "1"), expected
        yield f"call-{n}", identity + program("id(" * n + "1" + ")" * n), expected

    # Each additional block contributes one level. The return adds one more.
    for n in (127, 128):
        src = "int main(){" + "{" * n + "return " + grouped(128) + ";" + "}" * (n + 1)
        yield f"mixed-{n}", src, "syntax nesting limit" if n == 128 else ""

    # Nested for bodies and call arguments keep both recursive paths active.
    for n in (124, 125):
        expr = "id(" * 128 + "1" + ")" * 128
        source = identity + "int main(){" + "for(;;)" * n + "return " + expr + ";return 0;}"
        yield f"loop-call-{n}", source, "syntax tree nesting limit" if n == 125 else ""

    # Each braced body keeps both statement() and block() active.
    for n in (124, 125):
        expr = "id(" * 128 + "1" + ")" * 128
        src = identity + "int main(){" + "{" * n + "return " + expr + ";" + "}" * (n + 1)
        yield f"block-call-{n}", src, "syntax tree nesting limit" if n == 125 else ""

    # Fail inside the deepest argument while a tall left subtree is still live.
    left = "1" + "+1" * 250
    src = identity + "int main(){" + "{" * 127 + "return " + "id(" * 127 + left + "+;"
    yield "mixed-error-cleanup", src, "expected expression"

    for n in (251, 252, 253):
        expected = "syntax tree nesting limit" if n > 252 else ""
        yield f"tree-{n+4}", program("1" + "+1" * n), expected

    # A nearly complete tree must be cleaned up even when parsing fails.
    yield "missing-semicolon", program("1" + "+1" * 252).replace(";", ""), "expected ';'"
    yield "wide", "int main(){" + "print(1);" * 2000 + "return 0;}", ""
    yield "huge-depth", program(grouped(10000)), "syntax nesting limit"


def exercise(executable):
    errors = []
    count = 0
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "input.mc"
        for label, source, expected in cases():
            path.write_text(source, encoding="ascii")
            for mode in ("--ast", "--check", "--tac"):
                count += 1
                try:
                    run = subprocess.run([str(executable), mode, str(path)],
                                         capture_output=True, timeout=10)
                except subprocess.TimeoutExpired:
                    errors.append(f"{label} {mode} timeout")
                    continue
                err = run.stderr.decode(errors="replace")
                if expected:
                    passed = run.returncode == 1 and expected in err and not run.stdout
                else:
                    passed = run.returncode == 0 and not err and bool(run.stdout)
                    if mode == "--check":
                        passed = passed and run.stdout.strip() == b"OK"
                if not passed:
                    errors.append(f"{label} {mode} exit={run.returncode} {err[:150]}")
    return count, errors


if __name__ == "__main__":
    count, errors = exercise(Path(sys.argv[1]).resolve())
    print(f"{count} depth checks, {len(errors)} failures")
    for error in errors:
        print(error)
    sys.exit(bool(errors))
