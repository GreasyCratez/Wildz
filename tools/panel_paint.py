"""panel_paint.py - the print on Wildz's pressed-leaf cream panel (3x screen pixels).

    python tools/panel_paint.py     writes tools/chassis/print_<page>.png

A botanist's field case: cream paper with faint pressed ferns and leaves, dark moss ink, one ink per column.
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
CREAM = (232, 224, 200)
INK = (32, 44, 30)
SOFT = (84, 88, 68)
RULE = (150, 144, 116)
PRESSED = (122, 134, 84)
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def frame(d, box, title, tab):
    x0, y0, x1, y1 = box
    d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=9 * S, outline=SOFT, width=int(1.4 * S))
    f = font(19)
    w = sum(f.getlength(c) for c in title) / S + 1.8 * (len(title) - 1)
    d.rounded_rectangle([x0 * S, y0 * S, (x0 + w + 30) * S, (y0 + G.TAB_H) * S], radius=9 * S, fill=tab)
    d.rectangle([x0 * S, (y0 + 12) * S, (x0 + 12) * S, (y0 + G.TAB_H) * S], fill=tab)
    d.rectangle([(x0 + w + 18) * S, y0 * S, (x0 + w + 30) * S, (y0 + 12) * S], fill=tab)
    text(d, x0 + 15, y0 + G.TAB_H / 2.0 - 0.5, title, 19, (244, 240, 224), "lm", 1.8)


def scale(d, x, y, bipolar, steps=0):
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 12 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or 2 <= steps <= 12
        centre = bipolar and n % 2 == 1 and i == n // 2
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r + 4.5, r + (12 if centre else 10.5 if major else 8.5))]
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=INK if major else SOFT,
               width=int((3.2 if centre else 2.2 if major else 1.5) * S))


def frond(layer, x, y, ang, length, col, curl=0.5, leaf=1.0):
    """a pressed fern frond: a curved stem with paired leaflets getting smaller to the tip"""
    d = ImageDraw.Draw(layer)
    px, py, a = x, y, ang
    n = 22
    for i in range(n):
        t = i / n
        a += curl / n
        qx, qy = px + math.cos(a) * length / n, py + math.sin(a) * length / n
        d.line([(px * S, py * S), (qx * S, qy * S)], fill=col, width=int(max(1.0, 2.6 * (1 - t)) * S))
        if i > 1:
            ln = length * 0.17 * (1 - t * 0.82) * leaf
            for side in (-1, 1):
                b = a + side * 1.15
                pts = []
                for k in range(9):
                    u = k / 8
                    wob = math.sin(math.pi * u) * ln * 0.2
                    pts.append((qx + math.cos(b) * ln * u - math.sin(b) * wob, qy + math.sin(b) * ln * u + math.cos(b) * wob))
                for k in range(8, -1, -1):
                    u = k / 8
                    wob = -math.sin(math.pi * u) * ln * 0.2
                    pts.append((qx + math.cos(b) * ln * u - math.sin(b) * wob, qy + math.sin(b) * ln * u + math.cos(b) * wob))
                d.polygon([(p[0] * S, p[1] * S) for p in pts], fill=col)
        px, py = qx, qy


def paper():
    """cream rag paper: fibres and a very soft mottling, no rings, no blotches"""
    rng = np.random.default_rng(7)
    h, w = G.H * S, G.W * S

    def soft(n, blur):
        small = Image.fromarray((rng.random((max(2, h // n), max(2, w // n))) * 255).astype(np.uint8))
        return np.asarray(small.resize((w, h), Image.BICUBIC).filter(ImageFilter.GaussianBlur(blur)), np.float32) - 127
    v = soft(300, 40) * .022 + soft(3, 1.0) * .045
    im = np.array(CREAM, np.float32)[None, None] + v[..., None] * np.array([1, .98, .9], np.float32)
    im = Image.fromarray(np.clip(im, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    for _ in range(900):                                                       # short fibres
        x, y, a = rng.random() * G.W, rng.random() * G.H, rng.random() * math.pi
        ln = 3 + 7 * rng.random()
        c = (206, 196, 166) if rng.random() < .7 else (196, 200, 164)
        d.line([(x * S, y * S), ((x + ln * math.cos(a)) * S, (y + ln * math.sin(a)) * S)], fill=c, width=S)
    return im


def pressed(im, page):
    """two pressed ferns in the corners, faint, under the print"""
    layer = Image.new("RGBA", im.size)
    col = PRESSED + (64,)
    frond(layer, 1262, 640, -2.05, 260, col, -0.75)
    frond(layer, 1286, 560, -2.75, 170, col, 0.6)
    frond(layer, 10, 6, 0.55, 140, col, 0.8, 0.9)
    if page == "SPACE":
        frond(layer, 1110, 632, -1.75, 430, PRESSED + (80,), 0.55)
        frond(layer, 1010, 634, -1.95, 260, PRESSED + (72,), -0.7)
        frond(layer, 1210, 630, -1.45, 300, PRESSED + (72,), 0.85)
    im.paste(layer, (0, 0), layer)


def header(im, d, page):
    gc_mark.stamp(im, 80 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, INK)
    x = 196 + text(d, 196, G.HEADER_Y - 1, "WILDZ", 31, INK, "lm", 6.5, "black") + 20
    d.line([x * S, (G.HEADER_Y - 14) * S, x * S, (G.HEADER_Y + 14) * S], fill=SOFT, width=int(1.4 * S))
    text(d, x + 20, G.HEADER_Y, G.SUBTITLE[page], 22, SOFT, "lm", 0.4, "medium")
    w = text(d, G.W - 80, G.HEADER_Y, page, 22, INK, "rm", 3.2)
    layer = Image.new("RGBA", im.size)
    frond(layer, G.W - 86 - w - 58, G.HEADER_Y + 13, -0.65, 46, (70, 104, 62, 255), 0.35, 1.3)
    im.paste(layer, (0, 0), layer)
    d.line([34 * S, 57 * S, (G.W - 34) * S, 57 * S], fill=RULE, width=int(1.2 * S))


def paint(page, ground):
    im = ground.copy()
    d = ImageDraw.Draw(im)
    for _, box, _ in G.columns(page):
        d.rounded_rectangle([v * S for v in box], radius=9 * S, fill=(236, 229, 207))     # a clean label sheet under each column
    pressed(im, page)
    d = ImageDraw.Draw(im)
    header(im, d, page)
    for c, (caption, box, _) in enumerate(G.columns(page)):
        frame(d, box, caption, G.INKS[c])
    for i, cell in G.cells(page):
        p = G.parts(cell)
        par = panel.params[i]
        scale(d, p["knob"][0], p["knob"][1], par[3] < 0 and i != 0, len(par[7]) if par[6] == "choice" else 0)
        size, name = p["name_size"], G.short(i)
        while font(size).getlength(name) / S + 1.2 * len(name) > cell[2] - p["name"][0] - 1:
            size -= 1
        text(d, p["name"][0], p["name"][1], name, size, INK, "lm", 1.2)
    im.save(os.path.join(OUT, "print_%s.png" % page.lower()))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    ground = paper()
    for page in G.PAGES:
        paint(page, ground)
    print("print: %d pages" % len(G.PAGES))
