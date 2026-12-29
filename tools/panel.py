"""One ordered contract for Wildz: the parameter list (order and ids are permanent once released), which page and Q-Link
column each parameter is on, and src/wz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/wz_params.h and refreshes plugin.json
"""
import json
import pathlib

VERSION = "0.2.0"
UID = "Wldz"
DESCRIPTION = (
    "A synth that grows outdoors. Four layers of calculated nature (wind, rain, surf, creeks, birds, bugs, frogs, wolves, "
    "fire) and warm synths, blended by moving the sun or moon over a paper-cut landscape. Turn Tuned and the birds, drops "
    "and wind sing in your key. Weather with snow, time of day, four macros, echo and a long reverb. No samples."
)
root = pathlib.Path(__file__).resolve().parents[1]

NATURE = ["Soft Breeze", "Howling Wind", "Dry Leaves", "Soft Rain", "Tent Rain", "Storm", "Far Thunder", "Ocean", "Creek",
          "Lake Shore", "Cave Drips", "Dawn Chorus", "Blackbird", "Robin", "Wren", "Chickadee", "Warbler", "Finch",
          "Cuckoo", "Thrush", "Owl", "Dove", "Loon", "Gull", "Crickets", "Cicadas", "Bees", "Frogs", "Wolves", "Whale",
          "Campfire"]
SYNTHS = ["Warm Pad", "Glass Pad", "Air Choir", "Reed Organ", "Soft Strings", "Kalimba", "Harp", "Marimba",
          "Glass Bells", "Sing Bowl", "Wood Flute", "Pan Pipe", "Clarinet", "Round Sub", "Deep Drone", "Shimmer Keys"]
SOURCES = NATURE + SYNTHS
NOTES = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
SCALES = ["Major Penta", "Minor Penta", "Major", "Minor", "Dorian", "Lydian"]
ETIMES = ["1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/4 D", "1/2", "1/2 D"]
TARGETS = ["Off", "Blend X", "Blend Y", "Cutoff", "Weather", "Tuned", "Pan", "Pitch"]
SHAPES = ["Sine", "Triangle", "Wander", "Steps"]
OUTDOORS = ["With Keys", "Always On"]

pages = {}
params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)
refs = []


def page(label):
    global cols
    cols = pages.setdefault(label, [])


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def ref(id):
    refs.append((slots, len(slots), id))
    slots.append(None)


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, opts.index(index) if isinstance(index, str) else index, 0, len(opts) - 1, "", "choice", opts, 0)


def layer(L, src, part, near, level, pan):
    """part 0: the four you play; part 1: the fine ones"""
    if part == 0:
        choice(L.lower() + "_src", L + " Source", SOURCES, src)
        add(L.lower() + "_life", L + " Life", 50)
        add(L.lower() + "_near", L + " Near", near)
        add(L.lower() + "_tune", L + " Tuned", 100)
    else:
        add(L.lower() + "_pitch", L + " Pitch", 0, -24, 24, "st", "int")
        add(L.lower() + "_fine", L + " Fine", 0, -100, 100, "ct", "int")
        add(L.lower() + "_pan", L + " Pan", pan, -100, 100, "")
        add(L.lower() + "_tone", L + " Color", 0, -100, 100, "")


page("WILD")
col("LAND")
add("volume", "Volume", -8.0, -40.0, 6.0, "dB", dec=1)     # parameter 0: the MPC nudges it on every load
params.pop(); slots.pop()                                   # (re-added below so WILD reads Weather, Snow, Time, Tuned)
add("volume", "Volume", -8.0, -40.0, 6.0, "dB", dec=1)
slots.pop()
add("weather", "Weather", 25)
ref("snow")
add("time", "Time Of Day", 0)
add("tuned", "Tuned", 75)
add("life", "Life", 50)
slots.pop()                                               # Life is played from MOVE, KEY & SKY
col("BLEND")
for L, v in (("A", 80), ("B", 75), ("C", 70), ("D", 55)):
    add(L.lower() + "_level", L + " Level", v)
col("GROW")
add("dew", "Dew", 20)
add("bark", "Bark", 0)
add("breeze", "Breeze", 30)
add("moss", "Moss", 10)
col("PLAY")
add("tone", "Tone", 0, -100, 100, "")
add("attack", "Attack", 0.4, 0.005, 8.0, "s", "log", dec=2)
add("release", "Release", 3.0, 0.1, 15.0, "s", "log", dec=1)
add("space", "Space", 35)

page("NATURE")
for L, src, near, pan, level in (("A", "Creek", 65, -25, 0), ("B", "Blackbird", 55, 30, 0)):
    col("LAYER " + L)
    layer(L, src, 0, near, level, pan)
    col(L + " SHAPE")
    layer(L, src, 1, near, level, pan)

page("SYNTH")
for L, src, near, pan, level in (("C", "Warm Pad", 80, 0, 0), ("D", "Glass Bells", 60, 15, 0)):
    col("LAYER " + L)
    layer(L, src, 0, near, level, pan)
    col(L + " SHAPE")
    layer(L, src, 1, near, level, pan)

page("SHAPE")
col("ENVELOPE")
ref("attack")
add("decay", "Decay", 1.5, 0.02, 10.0, "s", "log", dec=2)
add("sustain", "Sustain", 80)
ref("release")
col("FILTER")
add("cutoff", "Cutoff", 3500.0, 80.0, 16000.0, "Hz", "log")
add("reso", "Resonance", 15)
add("keytrack", "Key Track", 50)
add("envamt", "Env Amount", 20, -100, 100, "")
col("FILTER ENV")
add("fattack", "Filter Attack", 0.6, 0.005, 8.0, "s", "log", dec=2)
add("fdecay", "Filter Decay", 2.0, 0.02, 10.0, "s", "log", dec=2)
add("fsustain", "Filter Sustain", 45)
add("frelease", "Filter Release", 2.0, 0.05, 10.0, "s", "log", dec=2)
col("PLAYING")
ref("volume")
add("velo", "Velocity", 55)
add("bend", "Bend Range", 2, 0, 12, "st", "int")
add("glide", "Glide", 0, 0, 1000, "ms", "int")

page("MOVE")
col("LFO")
add("lforate", "Lfo Rate", 0.12, 0.01, 8.0, "Hz", "log", dec=2)
add("lfodepth", "Lfo Depth", 25)
choice("lfotarget", "Lfo Target", TARGETS, "Off")
choice("lfoshape", "Lfo Shape", SHAPES)
col("PUCK")
add("px", "Blend X", 50, dec=1)
add("py", "Blend Y", 50, dec=1)
add("drift", "Drift", 0)
add("driftspeed", "Drift Speed", 30)
col("WILDLIFE")
add("gust", "Gusts", 55)
add("answer", "Answering", 45)
add("swell", "Swell", 40)
choice("outdoors", "Outdoors", OUTDOORS)
col("KEY & SKY")
choice("key", "Key", NOTES)
choice("scale", "Scale", SCALES)
ref("life")
ref("snow")            # added in 0.2.0, so it sits at the end of the list; on WILD too

page("SPACE")
col("AIR")
ref("space")
add("size", "Size", 65)
add("damp", "Damp", 40)
add("predelay", "Predelay", 20, 0, 200, "ms", "int")
col("ECHO")
add("echo", "Echo", 15)
choice("etime", "Echo Time", ETIMES, "1/4 D")
add("repeats", "Repeats", 40, 0, 95)
add("etone", "Echo Tone", 45)
col("WIDE")
add("width", "Width", 110, 0, 150)
add("lowcut", "Low Cut", 35, 20, 400, "Hz", "log")
add("shimmer", "Shimmer", 10)
col("OUT")
ref("volume")

# ---- written by the plugin, shown by the skin -------------------------------------------------------------------------
slots = []          # not on any page
SHOWN = [("rain", 7), ("wind", 7), ("water", 7), ("bird", 9), ("flash", 3), ("glow", 7)]
for n, frames in SHOWN:
    add("sh_" + n, "Show " + n.title(), 0, 0, frames - 1, "", "int")

# ---- appended after the first release: only ever add below this line ------------------------------------------------------
add("snow", "Snow", 0)                                      # 0.2.0. 0 = it rains, as in 0.1.x
SHOWN_LATER = [("snow", 7)]
for n, frames in SHOWN_LATER:
    add("sh_" + n, "Show " + n.title(), 0, 0, frames - 1, "", "int")

ID = {p[0]: i for i, p in enumerate(params)}
assert len(ID) == len(params), "duplicate id"
assert len({p[1] for p in params}) == len(params), "duplicate name"
for lst, pos, pid in refs:
    lst[pos] = ID[pid]
LIVE0 = ID["sh_rain"]
DISPLAY = {ID["sh_" + n] for n, _ in SHOWN + SHOWN_LATER}      # written by the plugin, never by the player
assert params[0][0] == "volume"
TABS = [(n, i, 0) for i, n in enumerate(["WILD", "NATURE", "SYNTH", "SHAPE", "MOVE", "SPACE"])]
TOUCH_ONLY = {"WILD": ["px", "py"]}


def generate():
    p = json.loads((root / "plugin.json").read_text(encoding="utf-8"))
    p.update(name="Wildz", manufacturer="GreasyCratez", kind="instrument", version=VERSION, uid=UID,
             file32="VST/wildz-arm32.so", file64="VST/wildz-arm64.so", url="https://greasy.wtf", description=DESCRIPTION)
    (root / "plugin.json").write_text(json.dumps(p, indent=2) + "\n", encoding="utf-8")
    consts = dict(kLive0="k" + params[LIVE0][0], kNature=len(NATURE), kSynths=len(SYNTHS), kLayerStride=ID["b_src"] - ID["a_src"])
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace wz {",
           "enum Param { " + ", ".join("k" + a[0] for a in params) + ", Count };",
           "constexpr int " + ", ".join("%s = %s" % kv for kv in consts.items()) + ";",
           "constexpr bool isDisplay(int i) { return %s; }" % " || ".join("i == k" + params[i][0] for i in sorted(DISPLAY)),
           "static const int kLayerFirst[4] = {" + ",".join("k%s_src" % l for l in "abcd") + "};",
           "static const int kLayerFine[4] = {" + ",".join("k%s_pitch" % l for l in "abcd") + "};",
           "static const int kLevel[4] = {" + ",".join("k%s_level" % l for l in "abcd") + "};",
           "static const char* const kUnit[] = { " + ", ".join(json.dumps(a[5]) for a in params) + " };",
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (pid, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        if k == "choice":
            src.append('    case %d: return mpc::choiceParam("%s","%s",{%s},%d);' % (i, pid, name, ",".join(json.dumps(t) for t in c), v))
        elif k == "int":
            src.append('    case %d: return mpc::intParam("%s","%s",%d,%d,%d,"");' % (i, pid, name, lo, hi, v))
        else:       # the unit is written by formatValue, or desktop hosts show it twice
            src.append('    case %d: return mpc::%sParam("%s","%s",%.6ff,%.6ff,%.6ff,"",%d);' % (i, k, pid, name, lo, hi, v, dec))
    src += ["    default: return {};", "    }", "}", "}"]
    (root / "src/wz_params.h").write_text("\n".join(src) + "\n", encoding="utf-8")
    print("panel: %d parameters (%d sound, %d display), %d tabs" % (len(params), len(params) - len(DISPLAY), len(DISPLAY), len(TABS)))


if __name__ == "__main__":
    generate()
