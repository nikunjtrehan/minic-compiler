"""Verify outputs independently, then report reproducible instruction counts."""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
exe = Path(sys.argv[1]).resolve()
cases = [
    ("sum", "30\n", 0, 1),
    ("loop", "5550\n", 5550, 1),
    ("branches", "5\n", 14, 2),
    ("control", "1\n2\n6\n24\n120\n", 0, 6),
    ("scopes", "true\n7\n", 0, 2),
    ("short_circuit", "3\ntrue\n", 0, 1),
]
def invoke(*args):
    return subprocess.run([str(exe), *map(str, args)], capture_output=True,
                          text=True, timeout=10)

def verify(run, expected):
    actual = run.returncode, run.stdout, run.stderr
    if actual != expected:
        raise SystemExit(f"{run.args}: expected {expected!r}, got {actual!r}")

# Require both success and the expected text for every inspection mode.
for mode, name, fragment in [
    ("--tokens", "sum", "integer 20"),
    ("--ast", "control", "Call factorial"),
    ("--symbols", "scopes", "local bool x"),
    ("--check", "control", "OK"),
    ("--tac", "short_circuit", "call noisy"),
    ("--quads", "control", "goto\t\t\tL"),
]:
    run = invoke(mode, root / "examples" / (name + ".mc"))
    if run.returncode or run.stderr or fragment not in run.stdout:
        raise SystemExit(f"bad inspection result: {run}")

if sys.platform.startswith("linux") and Path("/dev/full").exists():
    with open("/dev/full", "wb") as full:
        for level in ("-O0", "-O1"):
            run = subprocess.run([str(exe), level, "--run", str(root / "examples/sum.mc")],
                                 stdout=full, stderr=subprocess.PIPE, text=True, timeout=10)
            if run.returncode != 2 or run.stderr != "cannot write standard output\n":
                raise SystemExit(f"missed output error: {run}")
else:
    print("Skipped Linux /dev/full output failure check")

print("| Program | Generated O0 | Generated O1 | Executed O0 | Executed O1 |")
print("|---|---:|---:|---:|---:|")
for name, output, result, frames in cases:
    path = root / "examples" / (name + ".mc")
    counts = []
    for level in ("-O0", "-O1"):
        verify(invoke(level, "--run", path), (0, output, ""))
        stats = invoke(level, "--stats", path)
        match = re.fullmatch(r"instructions=(\d+) steps=(\d+) peak_frames=(\d+) result=(-?\d+)\n",
                             stats.stderr)
        if not match or stats.returncode or stats.stdout != output:
            raise SystemExit(f"bad stats for {path}: {stats}")
        size, steps, peak, returned = map(int, match.groups())
        if (peak, returned) != (frames, result):
            raise SystemExit(f"wrong stack depth or result for {path}: {stats.stderr}")
        listing = invoke(level, "--bytecode", path)
        if listing.returncode or listing.stderr or len(re.findall(r"^\d+  ", listing.stdout, re.M)) != size:
            raise SystemExit(f"disassembly mismatch for {path}")
        counts.append((size, steps))
    (s0, t0), (s1, t1) = counts
    print(f"| {name} | {s0} | {s1} | {t0} | {t1} |")
    if name in ("sum", "loop") and (s1 >= s0 or t1 >= t0):
        raise SystemExit(f"expected smaller code and fewer executed instructions for {name}")

path = root / "examples/effects.mc"
for level in ("-O0", "-O1"):
    for mode in ("--run", "--stats"):
        verify(invoke(level, mode, path),
               (3, "3\n4\n0\n2\n", f"{path}:17:17: runtime error: division by zero\n"))
for args in [(), ("-O2", "--run", path), ("--invalid", path), ("--run", root),
             ("--check", root / "missing-test-input.mc")]:
    r = invoke(*args)
    if r.returncode != 2 or r.stdout or not r.stderr:
        raise SystemExit(f"bad usage/read diagnostic: {r}")
