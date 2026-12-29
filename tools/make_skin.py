"""Wildz's skin: live controls over six Blender pages, and the paper-cut window on the first one.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview
"""
import argparse
import json
import os
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

here = Path(__file__).resolve().parent
sdk = Path(os.getenv("MPC_SDK", here.parents[2]))
sys.path.insert(0, str(sdk / "tools"))
from gen_ui import (  # noqa: E402
    Obj, obj, entry, component_definition as comp, action,
    knob_filmstrip_data, overlay_component, knob_overlay_data, dump_json,
)
import gc_mark, panel, wild_art  # noqa: E402  # gc_mark prints the Greasy.wtf logo via panel_paint.py
from panel_paint import font  # noqa: E402
import panel_geom as G  # noqa: E402
from knob_indent_line import indent_line_strip  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("params", type=Path)
ap.add_argument("out", type=Path)
ap.add_argument("--preview", type=Path, required=True)
args = ap.parse_args()
for path in (args.out, args.preview):
    path.mkdir(parents=True, exist_ok=True)

P = json.loads(args.params.read_text(encoding="utf-8"))["params"]
assert len(P) == len(panel.params) and all(p["name"] == q[1] for p, q in zip(P, panel.params)), \
    "panel.py and build/params.json disagree"

ID = panel.ID
CHASSIS = here / "chassis"
PTR = json.loads((CHASSIS / "pointer.json").read_text(encoding="utf-8"))

WARM = (240, 236, 208)
FOCUS = (196, 160, 96)
KNOB_BOX = 72
POINTER_FRAMES = 101

# what the previews show: the defaults, with the picture as if the creek and a bird are sounding
SHOW = {ID["sh_water"]: 3 / 6.0, ID["sh_bird"]: 4 / 8.0}
TEXT = {}


def handle(i): return "Parameter %d" % i
def rect(*v): return " ".join(str(int(round(x))) for x in v)
def argb(c): return "ff%02x%02x%02x" % tuple(c[:3])
def norm(i): return SHOW.get(i, P[i]["default"])


assets = {}
defs = {"knob overlay": overlay_component("KnobOverlay", knob_overlay_data(False), "ff1c1a18")}
tabs, links, touch = [], [], []
ACTS = [
    action("Mouse Down", "Q-Link", "Data", ""),
    action("Double Click", "Show Overlay", "Data", "knob overlay"),
    action("Enter Pressed", "Show Overlay", "Data", "knob overlay"),
]


def asset(name, make):
    if name not in assets:
        assets[name] = make()
    return name


def frame_of(name, frames, v):
    im = assets[name]
    h = im.height // frames
    f = min(frames - 1, max(0, int(round(v * (frames - 1)))))
    return im.crop((0, f * h, im.width, (f + 1) * h))


def shown(i):
    return TEXT.get(i, P[i]["display"])


def value_label(col, size, just="left"):
    return obj(
        ("version", 1),
        ("textStyle", obj(
            ("version", 1),
            ("font", obj(("version", 1), ("name", "Titillium Web"), ("style", "SemiBold"), ("height", float(size)))),
            ("colour", argb(col)),
            ("justification", just + " verticallyCentred"),
            ("case", "Original"),
        )),
        ("type", "Value"),
        ("handleName", "Data"),
    )


def focus(w, h, col):
    return entry(
        "focus", "Focus",
        obj(("version", 1), ("backgroundColour", "10ffffff"), ("outlineColour", argb(col)),
            ("backgroundInset", 1.0), ("outlineThickness", 2.0)),
        rect(0, 0, w, h), "No", "Show", "WhenFocussed",
    )


def film(file, frames, animated=False):
    pairs = [("version", 2), ("imageType", "FilmStrip"), ("colour", "0"),
             ("image", file), ("numFrames", frames), ("handleName", "Data")]
    if animated:
        pairs.append(("animated", True))
    return Obj(pairs)


def light(name, file, frames, i, x, y, lo, hi):
    """a film strip that is only there while its parameter is between lo and hi"""
    im = assets[file]
    w, h = im.width, im.height // frames
    e = entry(name, "Image", film(file, frames), rect(x, y, w, h), "No", "Hide", "Always",
              remap=[("Data", handle(i))], invalidating=["RangedEnabling/%d/%d/%d/%s" % (lo, hi, frames, handle(i))])
    kids.append(e)
    if round(norm(i) * (frames - 1)) >= lo:
        spot = frame_of(file, frames, norm(i))
        whole = Image.new("RGBA", fg.size)
        whole.paste(spot, (int(x), int(y)))
        fg.alpha_composite(whole)


def picture(name, file, frames, i, x, y):
    im = assets[file]
    w, h = im.width, im.height // frames
    kids.append(entry(name, "Image", film(file, frames), rect(x, y, w, h), "No", "Show", "Always",
                      remap=[("Data", handle(i))]))
    fg.alpha_composite(frame_of(file, frames, norm(i)), (int(x), int(y)))


def pointer_strip():
    c = KNOB_BOX / 2.0
    return indent_line_strip(
        KNOB_BOX, POINTER_FRAMES, (c, c + PTR["dy"]), (PTR["rx"], 0), (0, -PTR["ry"]),
        sweep=G.SWEEP, rho=(0.16, 0.95), width=0.19, depth=1.0, paint=(250, 246, 238),
    )


def live_text(x, y, w, h, s, size, col, just="left"):
    at = {"left": (x, "lm"), "horizontallyCentred": (x + w / 2.0, "mm"), "right": (x + w, "rm")}[just]
    f = ImageFont.truetype(str(here / "fonts" / "TitilliumWeb-Bold.ttf"), int(round(size * 0.74)))
    ImageDraw.Draw(fg).text((at[0], y + h / 2.0), s, font=f, fill=col, anchor=at[1])


def label(i, x, y, w, h, size, col=WARM, just="left"):
    kids.append(entry(P[i]["name"], "Label", value_label(col, size, just), rect(x, y, w, h), "No", "Show", "Always", remap=[("Data", handle(i))]))
    live_text(x, y, w, h, shown(i), size, col, just)


def cell(i, q, col):
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    p = G.parts(q)
    kx, ky = p["knob"]
    wx0, wy0, wx1, wy1 = p["window"]
    size = p["size"]
    file = asset("pointer.png", pointer_strip)
    text_w = wx1 - wx0 - 10
    key = "cell %d %d %d %s" % (w, text_w, size, argb(col))
    if key not in defs:
        defs[key] = comp(
            ACTS,
            [
                focus(w, h, FOCUS),
                entry("knob", "Knob", knob_filmstrip_data(file, POINTER_FRAMES),
                      rect(kx - x0 - KNOB_BOX / 2, ky - y0 - KNOB_BOX / 2, KNOB_BOX, KNOB_BOX), "No", "Show", "Always"),
                entry("value", "Label", value_label(col, size), rect(wx0 - x0 + 7, wy0 - y0, text_w, wy1 - wy0), "No", "Show", "Always"),
            ],
            "00000000",
        )
    kids.append(entry(P[i]["name"], key, obj(("version", 1), ("handleName", "Data")),
                      rect(x0, y0, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(i))]))
    touch.append((len(tabs), P[i]["name"], x0, y0, w, h))
    live_text(wx0 + 7, wy0, text_w, wy1 - wy0, shown(i), size, col)
    fg.alpha_composite(frame_of(file, POINTER_FRAMES, norm(i)), (int(kx - KNOB_BOX / 2), int(ky - KNOB_BOX / 2)))


def begin(name):
    global bg, fg, kids
    bg = Image.open(CHASSIS / ("plate_%s.png" % name.lower())).convert("RGBA")
    assert bg.size == (G.W, G.H)
    fg = Image.new("RGBA", bg.size)
    kids = []


def qmap(groups):
    q = {13 + c - 4 * r: v for c, col in enumerate(groups) for r, v in enumerate(col)}
    return Obj(("Q-Link %d" % n, q.get(n, -1)) for n in range(1, 17))


def finish(name, groups, boxes):
    num = len(tabs)
    _, key, sub = panel.TABS[num]
    assert panel.TABS[num][0] == name
    file = "page_%d.png" % num
    assets[file] = bg.convert("RGB")
    tabs.append(obj(
        ("version", 1),
        ("tabName", name),
        ("fnKeyIndex", key),
        ("fnKeySubIndex", sub),
        ("componentDefinition", comp([], kids, "ffd8d0b4", bg_image=file)),
        ("qlinkBoundsData", boxes),
    ))
    links.append(obj(("Tab", key + 1), ("SubTab", sub + 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))
    im = bg.copy()
    im.alpha_composite(fg)
    im.convert("RGB").save(args.preview / ("%d-%s.png" % (num + 1, name)))
    if not boxes:
        return
    d = ImageDraw.Draw(im)
    for b in boxes:
        x, y, w, h = map(int, b.split())
        d.rounded_rectangle((x, y, x + w, y + h), 6, outline=(220, 60, 30), width=2)
    im.convert("RGB").save(args.preview / ("%d-%s (Q-Link frames).png" % (num + 1, name)))


def moving(name, file, box, i):
    """a film strip over a band of the picture window; its frame is the parameter's value"""
    top, h = box
    x0, y0, x1, _ = G.PIC
    picture(name, file, assets[file].height // h, i, x0, y0 + top)


def window_picture():
    """the paper-cut view: sky by Time, clouds by Weather, the moving things by what is sounding, the puck on top"""
    x0, y0, x1, y1 = G.PIC
    asset("sky.png", wild_art.sky_strip)
    picture("sky", "sky.png", wild_art.SKY_F, ID["time"], x0, y0)
    for name, box, make, pid in (("clouds", wild_art.CLOUDS, wild_art.clouds, "weather"), ("flash", wild_art.FLASH, wild_art.flash, "sh_flash"),
                                 ("birds", wild_art.BIRD, wild_art.bird, "sh_bird"), ("water", wild_art.WATER, wild_art.water, "sh_water"),
                                 ("wind", wild_art.WIND, wild_art.wind, "sh_wind"), ("rain", wild_art.RAIN, wild_art.rain, "sh_rain"),
                                 ("snow", wild_art.SNOW, wild_art.snow, "sh_snow"),
                                 ("glow", wild_art.GLOW, wild_art.glow, "sh_glow")):
        asset(name + ".png", make)
        moving(name, name + ".png", box, ID[pid])
    for layer, (tx, ty) in zip("abcd", wild_art.TAGS):                       # which source sits in which corner
        label(ID[layer + "_src"], x0 + tx + 30, y0 + ty + 1, wild_art.TAG_W - 34, 28, 22, (244, 240, 218))
    orb = asset("orb.png", wild_art.orb)
    half = wild_art.ORB // 2
    pad = (x0 + 24, y0 + 76, x1 - 24, y1 - 52)
    kids.append(entry("puck", "XYPad", obj(("version", 1), ("xPositionHandle", handle(ID["px"])), ("yPositionHandle", handle(ID["py"])), ("image", orb)),
                      rect(pad[0], pad[1], pad[2] - pad[0], pad[3] - pad[1]), "No", "Show", "Always"))
    px = pad[0] + norm(ID["px"]) * (pad[2] - pad[0])
    py = pad[3] - norm(ID["py"]) * (pad[3] - pad[1])
    fg.alpha_composite(assets[orb], (int(px) - half, int(py) - half))


def build_page(name):
    begin(name)
    groups, boxes = [], []
    for caption, (fx0, fy0, fx1, fy1), col in G.columns(name):
        for i, q in col:
            cell(i, q, WARM)
        groups.append([i for i, _ in col])
        boxes.append(rect(fx0 + 3, G.ROW0 - 3, fx1 - fx0 - 6, G.PITCH * (len(col) - 1) + G.CELL_H + 6))
    if name == "WILD":
        window_picture()
    finish(name, groups, boxes)


# the MPC's Program mode: the first page's sixteen
PROGRAM_MODE = [ids for _, ids in panel.pages["WILD"]]
for name in G.PAGES:
    build_page(name)
# Overlap & completeness checks
for a in range(len(touch)):
    for b in range(a + 1, len(touch)):
        ta, na, ax, ay, aw, ah = touch[a]
        tb, nb, bx, by, bw, bh = touch[b]
        if ta == tb and ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah:
            sys.exit("touch areas overlap on page %d: %s / %s" % (ta + 1, na, nb))

placed = {n for _, n, *_ in touch}
placed |= {P[ID[k]]["name"] for k in ("px", "py")}
missing = [p[1] for p in [q for i, q in enumerate(panel.params) if i not in panel.DISPLAY] if p[1] not in placed]
assert not missing, "not on any page: %s" % missing
assert len(tabs) == len(panel.TABS)

total = 0
for name, im in assets.items():
    im.save(args.out / name, optimize=True)
    if not name.startswith("page_"):
        total += im.width * im.height * 4
print("skin: %d images, strips unpack to %.1f MB (pages %.1f MB)" %
      (len(assets), total / 1e6, len(tabs) * 1280 * 628 * 4 / 1e6))

strings = [obj(("key", handle(p["index"])), ("value", p["choices"]))
           for p in P if p["choices"] and panel.params[p["index"]][6] == "choice"]
info = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(
    ("version", 1),
    ("componentDefinitions", obj(
        ("version", 2),
        ("importFiles", []),
        ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs.items()]),
    )),
    ("replacementStrings", strings),
    ("info", info),
    ("tabs", tabs),
)
q = obj(
    ("version", 4),
    ("info", info),
    ("Screen Mode Q-Links", obj(("version", 4), ("map", links))),
    ("Program Mode Q-Links", qmap(PROGRAM_MODE)),
)
for fn, data in (("TUI", obj(("pageData", tui))), ("Q-Links", q)):
    (args.out / (fn + ".json")).write_text(dump_json(data) + "\n", encoding="utf-8")
