"""The 51 programs of Wildz. Writes src/wz_bank.h.

    python tools/bank.py            writes the bank with the levels in tools/bank_levels.json
    python tools/bank.py --level    first reads build/levels*.txt (from build/probe bank0..3) and evens the loudness out

Each program: name, the four sources (A B C D), then only what differs. The order is permanent once released: append, never insert.
"""
import json
import math
import sys
from pathlib import Path

import panel

root = Path(__file__).resolve().parents[1]
TARGET_DB, FLOOR_DB, PEAK_MAX = -21.0, -25.5, 0.89     # the probe's own measure (loudest tenth, four notes from C3 up)
LOW_MAX, LOW_MIN = -18.0, -22.0                        # the low chord's loudest 400 ms (must end inside -23 .. -14)
OUT_MAX = 0.0                                             # no program starts with Volume above 0 dB (user report, 0.1.1)
PROGRAMS = []


def prog(name, a, b, c, d, **kw):
    v = {"a_src": panel.SOURCES.index(a), "b_src": panel.SOURCES.index(b),
         "c_src": panel.SOURCES.index(c), "d_src": panel.SOURCES.index(d)}
    for k, x in kw.items():
        if k in ("etime", "lfotarget", "lfoshape", "outdoors", "key", "scale"):
            opts = panel.params[panel.ID[k]][7]
            x = opts.index(x)
        v[k] = x
    PROGRAMS.append((name, v))


DAWN, NOON, DUSK, NIGHT = 0, 33, 67, 100
# ---- dawn (program 0 is the first thing anyone hears) ------------------------------------------------------------------
prog("Morning By The Creek", "Creek", "Blackbird", "Warm Pad", "Kalimba", time=DAWN, weather=15, tuned=90, attack=.15, release=3.5, space=38,
     a_level=78, b_level=82, c_level=72, d_level=55, b_near=70, answer=65, life=60, dew=22, breeze=25)
prog("First Light Chorus", "Dawn Chorus", "Soft Breeze", "Glass Pad", "Glass Bells", time=DAWN, tuned=85, attack=1.2, space=45, dew=30, life=65)
prog("Robin At The Window", "Robin", "Soft Rain", "Soft Strings", "Harp", time=DAWN, weather=20, a_near=80, b_level=45, attack=.6, space=32)
prog("Mist On The Lake", "Lake Shore", "Loon", "Air Choir", "Sing Bowl", time=DAWN, tuned=100, attack=2.0, release=6, space=60, size=80, breeze=50)
prog("Dew On The Web", "Cave Drips", "Chickadee", "Glass Pad", "Shimmer Keys", time=DAWN, tuned=100, dew=70, space=50, shimmer=30, echo=28, b_near=40)
prog("Waking Meadow", "Warbler", "Bees", "Wood Flute", "Harp", time=DAWN, scale="Major", b_level=40, attack=.3, space=30, life=70)
# ---- noon ----------------------------------------------------------------------------------------------------------------------
prog("Cicada Heat", "Cicadas", "Dry Leaves", "Reed Organ", "Kalimba", time=NOON, weather=12, a_level=55, b_level=55, moss=30, space=28, tone=-10)
prog("Meadow Hum", "Bees", "Finch", "Warm Pad", "Marimba", time=NOON, a_level=60, scale="Lydian", attack=.2, release=2.0, d_level=70)
prog("Cuckoo Clockwork", "Cuckoo", "Creek", "Pan Pipe", "Marimba", time=NOON, tuned=100, attack=.1, release=1.6, echo=30, etime="1/4", space=25)
prog("Shade Under Oaks", "Dry Leaves", "Dove", "Soft Strings", "Clarinet", time=NOON, weather=30, b_near=50, attack=1.4, space=40, moss=25)
prog("Finch Feeder", "Finch", "Wren", "Kalimba", "Harp", time=NOON, a_near=75, b_near=45, attack=.05, release=1.8, echo=20, breeze=15, c_level=78, d_level=72)
prog("Open Window", "Soft Breeze", "Thrush", "Glass Pad", "Wood Flute", time=NOON, weather=28, attack=.8, space=34, d_level=62)
# ---- dusk ------------------------------------------------------------------------------------------------------------------------
prog("Golden Hour", "Thrush", "Creek", "Warm Pad", "Harp", time=DUSK, tuned=90, attack=1.0, release=5, space=45, dew=30, tone=-8)
prog("Gulls Going Home", "Ocean", "Gull", "Soft Strings", "Clarinet", time=DUSK, b_near=38, a_level=82, attack=2.2, release=7, space=55)
prog("Dove Lullaby", "Dove", "Crickets", "Air Choir", "Glass Bells", time=DUSK, tuned=100, attack=1.6, release=6, b_level=55, space=48, moss=20)
prog("Porch Swing", "Crickets", "Dry Leaves", "Reed Organ", "Kalimba", time=DUSK, moss=45, b_level=45, attack=.4, space=26, d_level=75)
prog("Frog Pond Supper", "Frogs", "Lake Shore", "Warm Pad", "Marimba", time=DUSK, a_near=68, attack=.5, release=3, life=65, space=34)
prog("Embers Early", "Campfire", "Owl", "Soft Strings", "Harp", time=DUSK, a_near=85, a_level=85, b_near=35, attack=1.0, space=36, tone=-15)
# ---- night ---------------------------------------------------------------------------------------------------------------------
prog("Night Meadow", "Crickets", "Owl", "Deep Drone", "Glass Bells", time=NIGHT, tuned=100, b_near=48, attack=2.5, release=8, space=55, size=82)
prog("Wolf Moon", "Wolves", "Howling Wind", "Deep Drone", "Air Choir", time=NIGHT, weather=38, a_near=40, attack=3.0, release=9, space=68, size=88, tone=-12, scale="Minor Penta")
prog("Whale Dream", "Whale", "Ocean", "Glass Pad", "Sing Bowl", time=NIGHT, tuned=90, b_near=45, b_level=55, attack=3.0, release=10, space=72, size=92, dew=35, shimmer=30, scale="Minor")
prog("Loon Across Water", "Loon", "Lake Shore", "Warm Pad", "Wood Flute", time=NIGHT, a_near=35, attack=2.4, release=8, space=62, echo=25, etime="1/2", scale="Minor Penta")
prog("Campfire Stories", "Campfire", "Crickets", "Clarinet", "Harp", time=NIGHT, a_near=92, a_level=88, b_near=40, b_level=50, attack=.3, space=28, c_level=55)
prog("Peepers At Midnight", "Frogs", "Crickets", "Round Sub", "Shimmer Keys", time=NIGHT, life=75, a_level=78, b_level=55, attack=.2, echo=32, repeats=55, space=40)
# ---- storm ----------------------------------------------------------------------------------------------------------------------
prog("Storm Coming In", "Storm", "Howling Wind", "Deep Drone", "Soft Strings", weather=72, time=DUSK, tuned=70, attack=2.0, release=7, space=45, scale="Minor")
prog("Tin Roof Rain", "Tent Rain", "Far Thunder", "Warm Pad", "Kalimba", weather=40, time=DUSK, attack=.6, a_near=88, b_near=35, space=30, moss=20)
prog("Grey Drizzle", "Soft Rain", "Dove", "Soft Strings", "Clarinet", weather=44, time=NOON, attack=1.8, release=5, b_near=42, space=50, tone=-18)
prog("Thunder Far Off", "Far Thunder", "Soft Rain", "Glass Pad", "Harp", weather=52, time=NIGHT, a_level=85, attack=1.6, space=58, size=84, scale="Dorian")
prog("Gale On The Cliff", "Howling Wind", "Ocean", "Air Choir", "Deep Drone", weather=68, time=DUSK, tuned=100, attack=2.2, release=8, space=50, gust=85, swell=70)
prog("Monsoon Temple", "Storm", "Cave Drips", "Sing Bowl", "Pan Pipe", weather=60, time=DUSK, tuned=100, space=65, size=86, echo=24, scale="Minor Penta", a_level=68)
# ---- shore and river -----------------------------------------------------------------------------------------------------------------------
prog("Slow Tide", "Ocean", "Soft Breeze", "Warm Pad", "Glass Bells", time=NOON, a_level=85, tuned=60, attack=2.6, release=8, space=46, lfotarget="Blend X", lfodepth=30, lforate=.05)
prog("Rock Pool", "Lake Shore", "Gull", "Glass Pad", "Marimba", time=NOON, b_near=45, attack=.3, release=3, d_level=68, dew=40)
prog("Mountain Stream", "Creek", "Wren", "Wood Flute", "Harp", time=DAWN, a_level=85, a_near=82, tuned=100, attack=.4, space=30, life=70, scale="Major")
prog("Harbour Night", "Lake Shore", "Far Thunder", "Reed Organ", "Round Sub", time=NIGHT, weather=34, moss=35, attack=1.2, release=5, space=44, tone=-20)
prog("Island Morning", "Ocean", "Warbler", "Kalimba", "Marimba", time=DAWN, a_level=65, b_near=70, attack=.05, release=2.2, scale="Lydian", echo=26, etime="1/8 D", c_level=80, d_level=70)
prog("Deep Water", "Whale", "Cave Drips", "Deep Drone", "Glass Pad", time=NIGHT, moss=55, a_near=50, attack=3.5, release=11, space=75, size=94, tone=-30, damp=60)
# ---- caves and strange places --------------------------------------------------------------------------------------------------------
prog("Crystal Cave", "Cave Drips", "Cave Drips", "Glass Pad", "Sing Bowl", tuned=100, dew=75, space=70, size=90, b_pitch=12, b_pan=50, a_pan=-40, shimmer=40, time=NOON)
prog("Stone Chapel", "Cave Drips", "Dove", "Air Choir", "Reed Organ", tuned=100, space=80, size=92, attack=2.0, release=8, b_near=30, time=DUSK)
prog("Fireflies", "Crickets", "Finch", "Shimmer Keys", "Glass Bells", time=NIGHT, a_pitch=12, b_near=25, tuned=100, dew=60, echo=40, repeats=55, etime="1/8 D", attack=.05, c_level=80)
prog("Moss Grown Radio", "Soft Rain", "Chickadee", "Reed Organ", "Kalimba", moss=85, bark=25, tone=-15, lowcut=110, time=NOON, space=28, a_level=60)
prog("Bark And Bramble", "Dry Leaves", "Campfire", "Clarinet", "Marimba", bark=70, weather=35, breeze=10, attack=.1, release=1.5, space=20, time=DUSK)
prog("Wind Harp", "Howling Wind", "Soft Breeze", "Harp", "Glass Bells", tuned=100, a_level=85, b_level=70, dew=45, breeze=70, attack=1.0, release=7, space=55, weather=35)
# ---- play: short, for melodies and beats -----------------------------------------------------------------------------------------------
prog("Hollow Log", "Frogs", "Dry Leaves", "Marimba", "Round Sub", time=DUSK, attack=.005, release=.8, decay=.6, space=20, a_level=45, b_level=35, c_level=88, d_level=75)
prog("Thumb Piano Grove", "Finch", "Creek", "Kalimba", "Warm Pad", time=DAWN, attack=.005, release=1.8, c_level=90, d_level=58, a_level=45, b_level=55, echo=24, etime="1/8 D", space=30)
prog("Forest Floor Bass", "Campfire", "Crickets", "Round Sub", "Clarinet", time=NIGHT, attack=.01, release=.5, sustain=85, cutoff=900, envamt=40, fdecay=.4, fsustain=10, c_level=92, d_level=55, a_level=50, b_level=35, space=14, glide=60)
prog("Outdoor Orchestra", "Dawn Chorus", "Creek", "Soft Strings", "Wood Flute", time=DAWN, outdoors="Always On", attack=.6, release=4, space=42, drift=40, driftspeed=25)
prog("Rainy Day Keys", "Soft Rain", "Chickadee", "Shimmer Keys", "Round Sub", weather=30, time=NOON, attack=.01, release=2.0, c_level=88, d_level=60, a_level=55, b_level=40, echo=22, space=34, decay=1.2)
prog("Moonlit Clarinet", "Crickets", "Frogs", "Clarinet", "Soft Strings", time=NIGHT, attack=.12, release=2.4, c_level=90, d_level=50, a_level=45, b_level=40, glide=90, space=46)
# ---- 0.2.0: winter -----------------------------------------------------------------------------------------------------------------------
prog("First Snow", "Soft Breeze", "Chickadee", "Glass Bells", "Warm Pad", time=DAWN, weather=34, snow=100, a_level=45, b_level=45, c_level=72, d_level=72, attack=.02, release=5, dew=35, echo=24, space=52, size=80)
prog("Snowed In", "Campfire", "Soft Breeze", "Shimmer Keys", "Soft Strings", time=NIGHT, weather=52, snow=100, a_level=60, b_level=36, c_level=88, d_level=84, attack=.01, release=2.8, decay=1.6, cutoff=6000, lowcut=95, space=38, moss=12, scale="Lydian")
prog("Blizzard Pass", "Howling Wind", "Wolves", "Deep Drone", "Air Choir", time=NIGHT, weather=88, snow=100, a_level=62, b_level=55, c_level=78, d_level=66, attack=1.8, release=7, tuned=95, space=58, size=88, scale="Minor")


def main():
    levels_file = root / "tools/bank_levels.json"
    levels = json.loads(levels_file.read_text()) if levels_file.exists() else {}
    if "--level" in sys.argv:
        for line in "\n".join(f.read_text() for f in sorted((root / "build").glob("levels?.txt"))).splitlines():
            parts = line.split("\t")
            if len(parts) < 5 or parts[0] != "LEVEL":
                continue
            name, rms, peak = parts[1], float(parts[2]), float(parts[3])
            now = levels.get(name, panel.params[0][2])
            low = float(parts[4])
            step = min(TARGET_DB - rms, 20 * math.log10(PEAK_MAX / max(peak, 1e-6)), LOW_MAX - low)
            step = max(step, FLOOR_DB - rms, LOW_MIN - low) if low + max(FLOOR_DB - rms, 0) <= LOW_MAX + 0.5 else step
            levels[name] = round(max(-30.0, min(OUT_MAX, now + step)), 1)
        levels_file.write_text(json.dumps(levels, indent=1) + "\n")
    names = [n for n, _ in PROGRAMS]
    assert len(set(names)) == len(names) == 51, len(names)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "wz_params.h"', "namespace wz {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[64]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = dict(v)
        if name in levels:
            v["volume"] = levels[name]
        for k, x in v.items():
            lo, hi = panel.params[panel.ID[k]][3:5]
            assert lo <= x <= hi, (name, k, x)
        assert len(v) <= 64 and len(name) <= 24, name
        items = ", ".join("{k%s, %gf}" % (k, x) if isinstance(x, float) and x != int(x) else "{k%s, %d}" % (k, x) for k, x in v.items())
        out.append('    {"%s", %d, {%s}},' % (name, len(v), items))
    out += ["};", "}"]
    (root / "src/wz_bank.h").write_text("\n".join(out) + "\n")
    print("bank: %d programs%s" % (len(PROGRAMS), "" if levels else " (not levelled yet)"))


if __name__ == "__main__":
    main()
