"""Turns build/source_levels.txt (build/probe levels) into src/wz_gains.h and the gain column of the synth table.

    build/probe levels && python tools/gains.py
"""
import pathlib
import re

root = pathlib.Path(__file__).resolve().parents[1]
N = 31
rows = {int(a): (float(b), float(c)) for a, b, c in (l.split("\t") for l in (root / "build/source_levels.txt").read_text().split("\n") if l)}
g_file = root / "src/wz_gains.h"
old = [float(x[:-1]) for x in re.findall(r"[0-9.]+f", g_file.read_text())]
new = []
for i in range(N):
    loud, peak = rows[i]
    step = -20.0 - loud
    step = min(step, 20 * __import__("math").log10(0.9 / max(peak, 0.01)) + 2.0)     # sharp sources keep their crackle
    new.append(min(12.0, max(0.1, old[i] * 10 ** (step / 20))))
g_file.write_text("// written by tools/gains.py from the probe's measurements\nstatic const float kGain[kSources] = { %s };\n"
                  % ", ".join("%.3ff" % v for v in new))
s_file = root / "src/wz_synth.h"
lines = s_file.read_text(encoding="utf-8").split("\n")
k = 0
for n, line in enumerate(lines):
    m = re.search(r"([0-9.]+)f \},(\s+// .*)$", line)
    if line.startswith("    { {") and m:
        loud, peak = rows[N + k]
        v = float(m.group(1)) * 10 ** ((-20.0 - loud) / 20)
        lines[n] = line[:m.start()] + "%.2ff },%s" % (v, m.group(2))
        k += 1
assert k == 16, k
s_file.write_text("\n".join(lines), encoding="utf-8")
print("gains written")
