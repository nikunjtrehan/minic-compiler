"""Package a native Release build and test its extracted files on this host."""
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
system = platform.system().lower()
if system not in ("linux", "windows") or platform.machine().lower() not in ("amd64", "x86_64"):
    raise SystemExit("Packaging requires an x86-64 Linux or Windows runner")

binary = Path(sys.argv[1]).resolve(strict=True)
name = f"minic-{system}-x86_64"
dist = root / "build" / "dist"
dist.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as temp:
    stage = Path(temp) / name
    stage.mkdir()
    shutil.copy2(binary, stage)
    shutil.copytree(root / "examples", stage / "examples")
    for doc in ("LICENSE", "CHANGELOG.md"):
        shutil.copy2(root / doc, stage)
    kind = "zip" if system == "windows" else "gztar"
    archive = shutil.make_archive(str(dist / name), kind, temp, name)
    unpacked = Path(temp) / "extracted"
    shutil.unpack_archive(archive, unpacked)
    folder = unpacked / name
    exe = folder / binary.name
    result = subprocess.run([str(exe), "--run", "examples/control.mc"], cwd=folder,
                            text=True, capture_output=True, timeout=10)
    if (result.returncode, result.stdout, result.stderr) != (0, "1\n2\n6\n24\n120\n", ""):
        raise SystemExit(f"Extracted example failed: {result}")
    subprocess.run([sys.executable, root / "tests/examples.py", exe], check=True)
    print(f"Verified {archive}")
