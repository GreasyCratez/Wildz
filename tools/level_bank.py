#!/usr/bin/env python3
"""Levels the 48 programs: renders them with the probe (3 processes), turns each one's Volume, and does it again.
    python tools/level_bank.py [passes]     starts from scratch, ends with a render that prints every program."""
import subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
root = Path(__file__).resolve().parent.parent

def run(*cmd):
    return subprocess.run([str(c) for c in cmd], cwd=root, capture_output=True, text=True)

def render():
    with ThreadPoolExecutor(3) as pool:
        return "".join(r.stdout for r in pool.map(lambda k: run(root / "build/probe.exe", "bank%d" % k), range(4)))

(root / "tools/bank_levels.json").unlink(missing_ok=True)
passes = int(sys.argv[1]) if len(sys.argv) > 1 else 4
for p in range(passes + 1):
    for cmd in ([sys.executable, "tools/bank.py"] + (["--level"] if p else []), [sys.executable, "tools/build_probe.py"]):
        r = run(*cmd)
        if r.returncode:
            sys.exit(r.stdout + r.stderr)
    out = render()
    print("pass %d: %d fails" % (p, out.count("FAIL")), flush=True)
print(out)
