"""Linux/GCC stack evidence. Run from the project root with Python 3."""
from pathlib import Path
import platform
import resource
import subprocess
import sys
from depth import exercise


def profile(target, kib):
    # Each worker changes only its own limits and those inherited by its CLI children.
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    _, hard = resource.getrlimit(resource.RLIMIT_STACK)
    resource.setrlimit(resource.RLIMIT_STACK, (kib * 1024, hard))
    count, errors = exercise(target)
    print(f"{kib} KiB | {count} tests | {len(errors)} failures", flush=True)
    for error in errors:
        print(error)
    return bool(errors)


def main():
    if len(sys.argv) == 3:
        return profile(Path(sys.argv[1]).resolve(), int(sys.argv[2]))
    print(platform.platform(), flush=True)
    subprocess.run(["g++", "--version"], check=True)
    root = Path.cwd()
    sources = sorted((root / "src").glob("*.cpp"))
    soft, hard = resource.getrlimit(resource.RLIMIT_STACK)
    print("Original soft/hard stack limits in bytes", soft, hard, flush=True)
    failed = False
    for mode in ("-O0", "-O2"):
        folder = root / "build" / ("stack" + mode)
        folder.mkdir(parents=True, exist_ok=True)
        binary = folder / "minic"
        flags = ["-std=c++17", mode, "-g", "-fstack-usage", "-I", str(root / "include")]
        print("GCC flags", *flags, flush=True)
        subprocess.run(["g++", *flags, *map(str, sources), "-o", str(binary)],
                       cwd=folder, check=True)
        reports = list(folder.glob("*.su"))
        if not reports:
            raise RuntimeError("GCC produced no stack usage reports")
        for file in sorted(reports):
            for line in file.read_text(errors="replace").splitlines():
                if any(key in line for key in ("Parser::", "Analyzer::", "Builder::",
                                                "printTree(", "Node::~Node")):
                    print(line, flush=True)
        # These are probe budgets, not a promise of a minimum supported stack.
        tested = 0
        for kib in (512, 1024, 2048, 4096, 8192):
            if hard != resource.RLIM_INFINITY and kib * 1024 > hard:
                print("Skipped above hard limit", kib, flush=True)
                continue
            result = subprocess.run([sys.executable, __file__, str(binary), str(kib)])
            tested += 1
            if result.returncode:
                failed = True
                print("Failure at", mode, kib, "KiB, worker exit", result.returncode, flush=True)
        if not tested:
            raise RuntimeError("No stack budget could be tested")
    return failed


if __name__ == "__main__":
    sys.exit(main())
