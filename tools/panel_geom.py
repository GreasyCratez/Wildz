"""panel_geom.py - where everything sits on Wildz's six pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one
file, so the art, the hardware and the touch areas cannot drift apart. It needs only panel.py.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))
PANEL_Z = 0.42
CHEEK = 24
KNOB = (0.33, 0.37)
CAP = 0.56
SWEEP = 270.0

HEADER_Y = 32
COL_TOP, COL_BOT = 64, 620
TAB_H = 26
ROW0, PITCH, CELL_H = 98, 129, 124
WIN_H = 42

# the picture window on the WILD page: an arch (the top is half an ellipse ARCH_RY high)
PIC = (820, 70, 1244, 610)
ARCH_RY = 120

PAGES = [t[0] for t in panel.TABS]
# moss, fern, lake, bark: one ink per column, the same on every page
INKS = [(70, 104, 62), (52, 112, 100), (84, 98, 128), (146, 92, 50)]
SUBTITLE = {"WILD": "the whole day on sixteen knobs", "NATURE": "layers A and B", "SYNTH": "layers C and D",
            "SHAPE": "envelopes and filter", "MOVE": "drift, wildlife, key and snow", "SPACE": "air, echo and width"}
NAMES = {"a_level": "LEVEL A", "b_level": "LEVEL B", "c_level": "LEVEL C", "d_level": "LEVEL D", "time": "TIME",
         "envamt": "ENV AMT", "fattack": "F ATTACK", "fdecay": "F DECAY", "fsustain": "F SUSTAIN", "frelease": "F RELEASE",
         "keytrack": "KEY TRACK", "lforate": "RATE", "lfodepth": "DEPTH", "lfotarget": "TARGET", "lfoshape": "SHAPE",
         "driftspeed": "SPEED", "etime": "TIME", "etone": "TONE", "bend": "BEND", "answer": "REPLIES", "velo": "VELOCITY"}


def columns_x(page):
    """(x of the first column, column width, gap)."""
    return (30, 190, 6) if page == "WILD" else (44, 292, 8)


def parts(cell):
    x0, y0, x1, y1 = cell
    if x1 - x0 < 200:
        return dict(knob=(x0 + 41, y0 + 66), name=(x0 + 79, y0 + 36), window=(x0 + 78, y0 + 56, x1 - 2, y0 + 56 + WIN_H), size=24, name_size=21)
    return dict(knob=(x0 + 50, y0 + 66), name=(x0 + 104, y0 + 36), window=(x0 + 100, y0 + 56, x1 - 9, y0 + 56 + WIN_H), size=27, name_size=22)


def short(i):
    pid, name = panel.params[i][:2]
    if pid in NAMES:
        return NAMES[pid]
    if pid[:2] in ("a_", "b_", "c_", "d_"):
        name = name[2:]
        if pid[:2] in ("c_", "d_"):
            name = {"Life": "Motion", "Tuned": "Steady"}.get(name, name)
    return name.upper()


def columns(page):
    """[(caption, frame, [(parameter, cell)])]"""
    x0, w, gap = columns_x(page)
    out = []
    for c, (caption, ids) in enumerate(panel.pages[page]):
        x = x0 + (w + gap) * c
        out.append((caption, (x, COL_TOP, x + w, COL_BOT),
                    [(i, (x + 5, ROW0 + PITCH * r, x + w - 5, ROW0 + PITCH * r + CELL_H)) for r, i in enumerate(ids)]))
    return out


def cells(page):
    return [q for _, _, col in columns(page) for q in col]
