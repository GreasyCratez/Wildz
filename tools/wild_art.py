"""wild_art.py - the paper-cut landscape in Wildz's picture window, and everything that moves over it.

Every strip is the size of the window (or a band of it), clipped to the arch. The sky strip follows Time Of Day, the
clouds follow Weather, and rain, wind, water, birds, lightning and fireflies are shown only while the plugin says so.
All shapes are drawn here by code.
"""
import math
import random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import panel_geom as G

W, H = G.PIC[2] - G.PIC[0], G.PIC[3] - G.PIC[1]
S = 2
SKY_F = 7
CLOUD_F = 6
# bands (top, height) of the moving strips inside the window
CLOUDS = (0, 250)
RAIN = (40, 380)
SNOW = (40, 420)
WIND = (170, 190)
WATER = (362, 76)
BIRD = (126, 130)
FLASH = (0, 320)
GLOW = (300, 230)
ORB = 70

# dawn, noon, dusk, night
SKY_TOP = [(144, 162, 190), (112, 168, 200), (96, 86, 134), (20, 30, 52)]
SKY_LOW = [(248, 204, 172), (220, 236, 224), (246, 160, 104), (58, 74, 96)]
RIDGE1 = [(164, 150, 172), (140, 176, 182), (150, 100, 130), (38, 52, 76)]
RIDGE2 = [(130, 130, 146), (112, 152, 146), (112, 76, 104), (30, 44, 62)]
HILL = [(116, 134, 108), (110, 148, 96), (92, 80, 76), (26, 42, 48)]
PINE = [(62, 88, 72), (56, 96, 64), (54, 52, 56), (14, 28, 32)]
LAKE = [(196, 176, 180), (128, 180, 196), (208, 130, 112), (40, 58, 86)]
MEADOW = [(146, 152, 96), (150, 170, 86), (132, 108, 66), (30, 48, 44)]
GRASS = [(110, 122, 72), (112, 140, 62), (96, 80, 46), (20, 36, 32)]
SHORE = [(170, 150, 128), (188, 174, 140), (150, 110, 92), (44, 54, 66)]
PETAL = [(240, 214, 196), (246, 238, 206), (240, 180, 120), (110, 126, 150)]


def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def at(pal, t):
    x = t * 3
    k = min(2, int(x))
    return mix(pal[k], pal[k + 1], x - k)


def arch_mask(scale=1):
    w, h, ry = W * scale, H * scale, G.ARCH_RY * scale
    m = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(m)
    d.ellipse((0, 0, w - 1, 2 * ry), fill=255)
    d.rectangle((0, ry, w, h), fill=255)
    return m


def layer(base, pts, col, lift=5, shade=70, edge=True):
    """one sheet of cut paper: a soft shadow above and behind it, a light top edge"""
    q = [(x * S, y * S) for x, y in pts]
    sh = Image.new("L", base.size, 0)
    ImageDraw.Draw(sh).polygon([(x, y - lift * S) for x, y in q], fill=shade)
    sh = sh.filter(ImageFilter.GaussianBlur(5 * S))
    base.paste(Image.new("RGB", base.size, (20, 18, 30)), (0, 0), sh)
    d = ImageDraw.Draw(base)
    d.polygon(q, fill=col)
    if edge:
        d.line(q + [q[0]], fill=mix(col, (255, 250, 235), 0.22), width=int(1.2 * S))


def ridge(y, amp, seed, peaks=5):
    rng = random.Random(seed)
    pts = [(-10, H + 10), (-10, y)]
    x = -10
    while x < W + 10:
        x += rng.uniform(W / peaks * 0.5, W / peaks)
        pts.append((x, y - rng.uniform(0, amp)))
        x += rng.uniform(20, 46)
        pts.append((x, y + rng.uniform(-4, amp * 0.35)))
    pts.append((W + 20, H + 10))
    return pts


def pine(base, x, y, h, col, rng):
    pts = [(x, y - h)]
    n = 5
    for i in range(1, n + 1):
        w = h * 0.34 * i / n + rng.uniform(-1, 2)
        yy = y - h + h * i / n
        pts.append((x + w, yy))
        if i < n:
            pts.append((x + w * 0.45, yy - 3))
    for i in range(n, 0, -1):
        w = h * 0.34 * i / n + rng.uniform(-1, 2)
        yy = y - h + h * i / n
        pts.append((x - w, yy))
        if i > 1:
            pts.append((x - w * 0.45 + w * 0.1, yy - h / n * 0.45))
    layer(base, pts, col, lift=3, shade=80, edge=True)


def landscape(t):
    """the whole view at time t (0 dawn, .33 noon, .67 dusk, 1 night), RGB at window size"""
    rng = random.Random(4)
    w, h = W * S, H * S
    top, low = np.array(at(SKY_TOP, t), np.float32), np.array(at(SKY_LOW, t), np.float32)
    g = np.clip(np.arange(h, dtype=np.float32) / (320 * S), 0, 1)[:, None, None] ** 1.2
    im = Image.fromarray((top + (low - top) * g).repeat(w, 1).astype(np.uint8), "RGB")
    d = ImageDraw.Draw(im)
    night = max(0.0, (t - 0.6) / 0.4)
    if night > 0:
        for _ in range(90):
            x, y, r = rng.uniform(0, W), rng.uniform(4, 250), rng.choice((0.7, 0.8, 1.1, 1.6))
            d.ellipse(((x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S), fill=mix(at(SKY_TOP, t), (238, 234, 214), 0.35 + 0.6 * night * rng.random()))
    layer(im, ridge(292, 92, 11, 3), at(RIDGE1, t), 6, 55)
    layer(im, ridge(322, 62, 23, 4), at(RIDGE2, t), 6, 65)
    # the lake
    layer(im, [(-10, 352), (W * 0.3, 345), (W * 0.7, 354), (W + 10, 346), (W + 10, H + 10), (-10, H + 10)], at(LAKE, t), 4, 60)
    d = ImageDraw.Draw(im)
    for _ in range(60):
        x, y = rng.uniform(40, W - 10), rng.uniform(362, 442)
        ln = rng.uniform(10, 46)
        d.line(((x * S, y * S), ((x + ln) * S, y * S)), fill=mix(at(LAKE, t), at(SKY_TOP, t) if rng.random() < .5 else (255, 246, 226), 0.30), width=2 * S)
    # the woods on the left
    layer(im, [(-10, 300), (40, 292), (96, 318), (150, 352), (196, 372), (120, 392), (-10, 398)], at(HILL, t), 6, 70)
    for x, y, hh in ((14, 330, 96), (58, 318, 80), (100, 340, 92), (36, 372, 112), (140, 366, 70), (84, 380, 88), (6, 392, 104), (168, 378, 46)):
        pine(im, x, y, hh, mix(at(PINE, t), at(HILL, t), 0.18 if hh < 90 else 0.0), rng)
    # a far spit of land with small pines on the right
    layer(im, [(W + 10, 328), (W - 40, 332), (W - 92, 348), (W - 130, 356), (W - 60, 362), (W + 10, 362)], at(HILL, t), 4, 60)
    for x, hh in ((W - 26, 44), (W - 48, 32), (W - 74, 24), (W - 8, 36)):
        pine(im, x, 348, hh, mix(at(PINE, t), at(HILL, t), 0.25), rng)
    # near shore and meadow
    layer(im, [(-10, 432), (50, 424), (110, 446), (150, 478), (176, H + 10), (-10, H + 10)], at(SHORE, t), 7, 85)
    layer(im, [(96, H + 10), (130, 488), (196, 456), (270, 446), (340, 424), (W + 10, 418), (W + 10, H + 10)], at(MEADOW, t), 8, 90)
    layer(im, [(120, H + 10), (190, 508), (268, 490), (356, 494), (W + 10, 470), (W + 10, H + 10)], mix(at(MEADOW, t), at(GRASS, t), 0.55), 7, 85)
    d = ImageDraw.Draw(im)
    for x, y, r in ((40, 470, 15), (78, 500, 10), (24, 516, 20), (104, 524, 12), (60, 536, 8)):              # shore stones
        layer(im, [(x + r * 1.35 * math.cos(a * math.pi / 8), y + r * 0.72 * math.sin(a * math.pi / 8)) for a in range(16)],
              mix(at(SHORE, t), at(RIDGE2, t), 0.45), 3, 90)
    d = ImageDraw.Draw(im)
    for _ in range(46):                                                                                        # reeds
        x = rng.gauss(132, 24) if rng.random() < .6 else rng.gauss(8, 14)
        y0 = rng.uniform(470, 546)
        hh, lean = rng.uniform(34, 92), rng.uniform(-12, 12)
        d.line(((x * S, y0 * S), ((x + lean * 0.4) * S, (y0 - hh * 0.6) * S), ((x + lean) * S, (y0 - hh) * S)), fill=at(GRASS, t), width=int(2.2 * S))
        if rng.random() < 0.3:
            d.ellipse(((x + lean - 3) * S, (y0 - hh - 2) * S, (x + lean + 3) * S, (y0 - hh + 15) * S), fill=mix(at(SHORE, t), (90, 56, 30), 0.6))
    for _ in range(340):                                                                                       # grass blades
        x, y0 = rng.uniform(150, W), rng.uniform(452, H + 6)
        if y0 < 470 and x < 260:
            continue
        hh, lean = rng.uniform(8, 24), rng.uniform(-7, 7)
        d.polygon([((x - 1.8) * S, y0 * S), ((x + 1.8) * S, y0 * S), ((x + lean) * S, (y0 - hh) * S)], fill=mix(at(GRASS, t), at(MEADOW, t), rng.random() * 0.6))
    for _ in range(46):                                                                                        # flowers
        x, y = rng.uniform(178, W - 8), rng.uniform(466, H - 6)
        r = rng.uniform(2.6, 5.0)
        c = at(PETAL, t) if rng.random() < .7 else mix(at(PETAL, t), (196, 96, 108), 0.55)
        for k in range(5):
            a = k * math.tau / 5
            cx, cy = x + r * math.cos(a), y + r * math.sin(a) * 0.8
            d.ellipse(((cx - r * .7) * S, (cy - r * .6) * S, (cx + r * .7) * S, (cy + r * .6) * S), fill=c)
        d.ellipse(((x - r * .5) * S, (y - r * .4) * S, (x + r * .5) * S, (y + r * .4) * S), fill=mix(c, (210, 150, 40), 0.7))
    im = im.resize((W, H), Image.LANCZOS)
    # paper grain
    a = np.asarray(im, np.float32)
    n = np.random.default_rng(3).normal(0, 2.6, (H, W))[..., None]
    return Image.fromarray(np.clip(a + n, 0, 255).astype(np.uint8), "RGB")


def corner_tags(im):
    """small dark paper tags, one per corner of the puck's square: A top left, B top right, C and D below"""
    from panel_paint import font, S as PS
    over = Image.new("RGBA", (W * PS, H * PS))
    d = ImageDraw.Draw(over)
    for letter, (x, y) in zip("ABCD", TAGS):
        d.rounded_rectangle([x * PS, y * PS, (x + TAG_W) * PS, (y + 30) * PS], radius=8 * PS, fill=(26, 36, 26, 215))
        d.ellipse([(x + 4) * PS, (y + 4) * PS, (x + 26) * PS, (y + 26) * PS], fill=(232, 224, 200, 255))
        d.text(((x + 15) * PS, (y + 15) * PS), letter, font=font(20), fill=(32, 44, 30, 255), anchor="mm")
    over = over.resize((W, H), Image.LANCZOS)
    im = im.convert("RGBA")
    im.alpha_composite(over)
    return im


TAG_W = 152
TAGS = [(14, 98), (W - TAG_W - 14, 98), (14, H - 44), (W - TAG_W - 14, H - 44)]


def strip(frames, w, h):
    out = Image.new("RGBA", (w, h * len(frames)))
    for k, f in enumerate(frames):
        out.paste(f, (0, k * h))
    return out


def clip(f, top):
    """clip a band frame to the arch"""
    m = arch_mask().crop((0, top, W, top + f.height))
    a = np.minimum(np.asarray(f.split()[3]), np.asarray(m))
    f.putalpha(Image.fromarray(a))
    return f


def sky_strip():
    frames = []
    m = arch_mask(4).resize((W, H), Image.LANCZOS)
    for k in range(SKY_F):
        f = corner_tags(landscape(k / (SKY_F - 1)))
        f.putalpha(m)
        frames.append(f)
    return strip(frames, W, H)


def band(box, draw, n):
    top, h = box
    frames = []
    for k in range(n):
        f = Image.new("RGBA", (W * S, h * S))
        if k:
            draw(f, ImageDraw.Draw(f), k, h)
        frames.append(clip(f.resize((W, h), Image.LANCZOS), top))
    return strip(frames, W, h)


def cloud_shape(f, x, y, w, col, a):
    lay = Image.new("RGBA", f.size)
    d = ImageDraw.Draw(lay)
    for dx, dy, r in ((-.36, .04, .17), (-.14, -.09, .24), (.13, -.05, .21), (.35, .05, .15)):
        d.ellipse(((x + dx * w - r * w) * S, (y + dy * w - r * w * .8) * S, (x + dx * w + r * w) * S, (y + dy * w + r * w * .8) * S), fill=col + (a,))
    d.rectangle(((x - .5 * w) * S, (y + .04 * w) * S, (x + .5 * w) * S, (y + .16 * w) * S), fill=col + (a,))
    d.ellipse(((x - .56 * w) * S, (y - .02 * w) * S, (x - .36 * w) * S, (y + .16 * w) * S), fill=col + (a,))
    d.ellipse(((x + .36 * w) * S, (y - .02 * w) * S, (x + .56 * w) * S, (y + .16 * w) * S), fill=col + (a,))
    sh = lay.split()[3].point(lambda v: v * 2 // 5).filter(ImageFilter.GaussianBlur(5 * S))
    dark = Image.new("RGBA", f.size, (20, 20, 34, 0))
    dark.putalpha(sh)
    f.alpha_composite(dark, (0, 5 * S))
    f.alpha_composite(lay)


def veil(size, col, a):
    """a flat tint that is strongest at the top and gone at the bottom"""
    w, h = size
    g = (np.clip((1 - np.arange(h) / (h - 1.0)) * 1.7, 0, 1) * a).astype(np.uint8)
    out = Image.new("RGBA", size, col + (0,))
    out.putalpha(Image.fromarray(np.repeat(g[:, None], w, 1)))
    return out


def clouds():
    def draw(f, d, k, h):
        rng = random.Random(31)
        spots = [(86, 62, 100), (330, 44, 86), (214, 96, 128), (46, 128, 120), (376, 120, 130), (220, 40, 150), (130, 132, 140), (300, 140, 150), (20, 40, 120)]
        col = mix((244, 238, 224), (84, 92, 112), (k - 1) / 4.0)
        if k >= 3:                                                     # the sky itself turns grey, fading out downwards
            f.alpha_composite(veil(f.size, (58, 66, 84), (k - 2) * 46))
        for i, (x, y, w) in enumerate(spots[:1 + k * 8 // 5]):
            cloud_shape(f, x, y, w * (0.9 + 0.06 * k), mix(col, (40, 46, 64), 0.12 * (i % 3) * (k / 5)), 225 + 6 * k)
    return band(CLOUDS, draw, CLOUD_F)


def rain():
    def draw(f, d, k, h):
        rng = random.Random(5)
        for i in range(150):
            x, y0 = rng.uniform(-20, W + 60), rng.uniform(0, h)
            y = (y0 + k * h / 6.0 * (1 + (i % 2))) % h
            ln = rng.uniform(12, 24)
            d.line(((x * S, y * S), ((x - ln * 0.32) * S, (y + ln) * S)), fill=(214, 232, 240, 150 if i % 3 else 215), width=int(1.6 * S))
    return band(RAIN, draw, 7)


def snow():
    """two depths of paper flakes; the pattern repeats every h/2 and h/4, which is exactly six frames of falling"""
    def draw(f, d, k, h):
        rng = random.Random(11)
        for i in range(74):
            near = i % 3 == 0
            period = h / 2.0 if near else h / 4.0
            x, y0, r = rng.uniform(-10, W + 10), rng.uniform(0, period), rng.uniform(3.4, 5.6) if near else rng.uniform(1.5, 2.8)
            sway, turn = rng.uniform(0, math.tau), rng.uniform(0, math.pi)
            for c in range(-1, 2 if near else 4):
                y = y0 + (c + k / 6.0) * period
                px = x + (9 if near else 5) * math.sin(k * math.tau / 6 + sway) + 23 * math.sin(c * 2.4 + i)
                if near:                                               # a six-armed cut-out
                    for a in range(3):
                        u, v = math.cos(turn + a * math.pi / 3), math.sin(turn + a * math.pi / 3)
                        d.line(((px - r * u) * S, (y - r * v) * S, (px + r * u) * S, (y + r * v) * S), fill=(252, 252, 248, 245), width=int(1.7 * S))
                else:
                    d.ellipse(((px - r) * S, (y - r) * S, (px + r) * S, (y + r) * S), fill=(246, 249, 250, 215))
    out = band(SNOW, draw, 7)
    h, edge = SNOW[1], 26                                              # flakes appear and melt away, never cut by the edge of the strip
    rows = np.arange(out.height) % h
    soft = np.clip(np.minimum(rows, h - 1 - rows) / edge, 0, 1)[:, None]
    a = np.asarray(out.split()[3], np.float32) * soft
    out.putalpha(Image.fromarray(a.astype(np.uint8)))
    return out


def leaf(d, x, y, a, r, col):
    pts = []
    for k in range(17):
        u = k / 16 * math.tau
        px, py = r * math.cos(u), r * 0.46 * math.sin(u) * (1 - 0.3 * math.cos(u))
        pts.append(((x + px * math.cos(a) - py * math.sin(a)) * S, (y + px * math.sin(a) + py * math.cos(a)) * S))
    d.polygon(pts, fill=col)
    d.line(((x - r * math.cos(a)) * S, (y - r * math.sin(a)) * S, (x + r * math.cos(a)) * S, (y + r * math.sin(a)) * S), fill=(70, 52, 30, 255), width=S)


def wind():
    def draw(f, d, k, h):
        rng = random.Random(8)
        for i in range(7):                                             # gusts: long curls of pale paper
            x = (rng.uniform(0, W) + k * W / 6.0) % (W + 120) - 90
            y = rng.uniform(14, h - 30)
            pts = [((x + j * 5) * S, (y + 7 * math.sin(j / 4.0 + i)) * S) for j in range(20)]
            for j in range(1, 12):
                a = j / 12 * math.tau * 0.8
                pts.append(((x + 98 + 9 * math.sin(a)) * S, (y + 7 * math.sin(20 / 4.0 + i) - 9 + 9 * math.cos(a)) * S))
            d.line(pts, fill=(250, 244, 228, 190), width=int(2.4 * S), joint="curve")
        cols = [(196, 120, 50, 255), (162, 146, 62, 255), (178, 84, 46, 255), (214, 164, 70, 255)]
        for i in range(14):                                            # leaves tumbling across
            x = (rng.uniform(0, W) + k * W / 6.0 * (1 + i % 2)) % (W + 40) - 20
            y = rng.uniform(16, h - 16) + 13 * math.sin(k * 1.05 + i)
            leaf(d, x, y, k * 1.047 + i, rng.uniform(6, 11), cols[i % 4])
    return band(WIND, draw, 7)


def water():
    def draw(f, d, k, h):
        rng = random.Random(13)
        for i in range(44):
            x, y = rng.uniform(30, W - 20), rng.uniform(6, h - 8)
            ph = (k / 6.0 + rng.random()) % 1.0
            ln = 6 + 30 * math.sin(math.pi * ph)
            d.line((((x + 10 * ph - ln / 2) * S, y * S), ((x + 10 * ph + ln / 2) * S, y * S)), fill=(255, 250, 232, int(70 + 170 * math.sin(math.pi * ph))), width=int(2.2 * S))
    return band(WATER, draw, 7)


def bird():
    def draw(f, d, k, h):
        for i, (dx, dy, sz) in enumerate(((0, 40, 17), (-46, 66, 12), (-70, 26, 9))):
            u = (k - 1) / 7.0
            x, y = 40 + u * (W - 40) + dx, dy + 18 * (1 - u) - 6 * math.sin(u * 3)
            flap = math.sin(k * 2.2 + i) * 0.8
            col = (38, 40, 48, 255)
            for side in (-1, 1):
                d.polygon([(x * S, y * S), ((x + side * sz * 0.55) * S, (y - sz * 0.62 * flap - 3) * S),
                           ((x + side * sz * 1.4) * S, (y - sz * 0.45 * flap) * S), ((x + side * sz * 0.5) * S, (y - sz * 0.3 * flap + 3) * S),
                           (x * S, (y + 5) * S)], fill=col)
            d.ellipse(((x - 3) * S, (y - 2) * S, (x + 3) * S, (y + 8) * S), fill=col)
    return band(BIRD, draw, 9)


def flash():
    def draw(f, d, k, h):
        f.alpha_composite(veil(f.size, (236, 236, 255), 70 if k == 1 else 130))
        if k == 2:
            d = ImageDraw.Draw(f)
            x, y = 292, 8
            pts = [(x, y), (x - 26, 58), (x - 6, 60), (x - 42, 122), (x - 18, 120), (x - 48, 204), (x + 4, 100), (x - 18, 102), (x + 18, 46), (x, 46), (x + 24, 8)]
            d.polygon([(a * S, b * S) for a, b in pts], fill=(255, 246, 204, 255))
    return band(FLASH, draw, 3)


def glow():
    def draw(f, d, k, h):
        rng = random.Random(21)
        lay = Image.new("RGBA", f.size)
        core = ImageDraw.Draw(lay)
        for i in range(26):
            x, y = rng.uniform(20, W - 20), rng.uniform(14, h - 14)
            b = 0.5 + 0.5 * math.sin(k * 1.047 + i * 2.4)
            x, y = x + 7 * math.sin(k * 1.047 + i), y + 5 * math.cos(k * 1.047 + i * 2)
            r = 2.0 + 2.0 * b
            core.ellipse(((x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S), fill=(248, 244, 160, int(90 + 165 * b)))
        halo = lay.filter(ImageFilter.GaussianBlur(5 * S))
        f.alpha_composite(halo)
        f.alpha_composite(halo)
        f.alpha_composite(lay)
    return band(GLOW, draw, 7)


def orb():
    """the sun by day, the moon by night: a disc of pale paper with a soft halo. It is the puck you drag"""
    n = ORB * 4
    yy, xx = np.mgrid[0:n, 0:n] / 4.0 - ORB / 2.0
    r = np.hypot(xx, yy)
    halo = np.clip(1 - (r - 18) / 17.0, 0, 1) ** 1.8 * 0.62
    a = np.where(r <= 20, 1.0, halo)
    col = np.zeros((n, n, 3)) + np.array([255, 240, 196])
    disc = r <= 20
    light = np.clip(1 - np.hypot(xx + 6, yy + 7) / 34, 0, 1)
    col[disc] = (np.array([232, 214, 170]) + np.outer(light[disc], np.array([23, 38, 70])))
    col = np.where((np.abs(r - 20) < 1.1)[..., None], np.array([120, 96, 56]), col)
    im = Image.fromarray(np.dstack([np.clip(col, 0, 255), a * 255]).astype(np.uint8), "RGBA")
    d = ImageDraw.Draw(im)
    for x, y, q in ((-6, -4, 4), (5, 6, 5.5), (7, -8, 2.5), (-8, 9, 2.5)):
        cx, cy = (x + ORB / 2) * 4, (y + ORB / 2) * 4
        d.ellipse((cx - q * 4, cy - q * 4, cx + q * 4, cy + q * 4), fill=(226, 204, 158, 255))
    return im.resize((ORB, ORB), Image.LANCZOS)


def tile_art():
    """the Sounds mode tile's background: the dusk view with the orb"""
    v = landscape(0.64).convert("RGBA")
    v.alpha_composite(orb().resize((110, 110), Image.LANCZOS), (250, 190))
    return v.crop((0, 190, W, 190 + int(W * 110 / 270))).resize((540, 220), Image.LANCZOS).convert("RGB")
