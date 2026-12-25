#!/usr/bin/env python3
"""Every Q-Linked parameter turned on the real library while keys are played (the shared qlink_check plays no notes).
Run after tools/build_all.py:  python tools/qlink_notes.py"""
import json, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
HERE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
import build as sdk_build

exe = HERE / "build" / "qlink_notes.exe"
src = HERE / "tools" / "qlink_notes.cpp"
if "--long" in sys.argv:        # 20 s per position, for slow or chance-driven controls
    sys.argv.remove("--long")
    src = HERE / "build" / "qlink_long.cpp"
    src.write_text((HERE / "tools" / "qlink_notes.cpp").read_text().replace("N = 96000 /", "N = 960000 /"))
    exe = HERE / "build" / "qlink_long.exe"
subprocess.run(sdk_build.find_zig(None) + ["c++", "-O2", "-std=c++17", "-I", str(HERE.parents[1] / "framework"),
               str(src), "-o", str(exe)], check=True)
params = json.loads((HERE / "build" / "params.json").read_text())["params"]
bend = next(p["index"] for p in params if p["name"] == "Bend Range")
ids = sys.argv[1:] or [str(p["index"]) for p in params if not p["name"].startswith("Show")]
# Answering is a chance of a reply and Swell is a slow wave: both need the longer listen (--long)
jobs = [(["--bend", str(bend)] if int(i) == bend else []) + [i] for i in ids]
dll = str(HERE / "build" / "native" / "wildz.dll")
look = 0
with ThreadPoolExecutor(3) as pool:
    for r in pool.map(lambda j: subprocess.run([str(exe), dll] + j, capture_output=True, text=True), jobs):
        print("\n".join(s for s in r.stdout.splitlines() if not s.startswith("repeat")))
        look += r.returncode != 0
print("qlink_notes: %d of %d to look at" % (look, len(jobs)))
