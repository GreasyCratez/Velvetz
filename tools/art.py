"""Velvetz artwork that is not part of the rendered panel, drawn from code (Pillow + NumPy).

STAGE's little theatre: a velvet curtain, a wooden floor and six players (violin, viola, cello; horn, organ, choir),
each a film strip from dark to lit under its own light, the section meters and the ensemble's three delay lines going
round; VOICE's window: a microphone and eight bars; the small pictures of the choices in the read-outs; the Sounds mode
tile's background. The panel itself is tools/panel_paint.py + tools/render_plates.py. All of it is original.
"""
import math
from functools import lru_cache
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import panel
import panel_geom as G

HERE = Path(__file__).resolve().parent
LCD = (218, 142, 206)             # the lit orchid of the displays
INK = (44, 8, 40)                 # what is written on them
GLOW = (240, 170, 226)            # the light on the stage, lit segments
UNLIT = (58, 34, 54)              # an unlit segment
CAPTION = (198, 150, 188)         # words in the dark windows
S = 4                             # everything is drawn four times too big, then reduced


@lru_cache(None)
def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(str(HERE / "fonts" / name), size)


def text(im, xy, s, size=24, col=INK, anchor="lm", kind="semi", track=0.0):
    d = ImageDraw.Draw(im)
    f = font(size, kind)
    if not track:
        d.text(xy, s, font=f, fill=col, anchor=anchor)
        return
    widths = [d.textlength(ch, font=f) for ch in s]
    total = sum(widths) + track * (len(s) - 1)
    x, y = xy
    x -= total / 2 if anchor[0] == "m" else total if anchor[0] == "r" else 0
    for ch, w in zip(s, widths):
        d.text((x, y), ch, font=f, fill=col, anchor="l" + anchor[1])
        x += w + track


def strip(frames):
    w, h = frames[0].size
    im = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        im.paste(f, (0, i * h))
    return im


# ---- the players --------------------------------------------------------------------------------------------------------
def smooth(points, n=24, closed=False):
    """A Catmull-Rom curve through points."""
    p = [np.array(q, float) for q in points]
    p = [p[-1]] + p + p[:2] if closed else [2 * p[0] - p[1]] + p + [2 * p[-1] - p[-2]]
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        for t in np.linspace(0, 1, n, endpoint=False):
            out.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3)))
    return out if closed else out + [tuple(p[-2])]


def shaded(mask, light, dark, gloss=0.5, bulge=9):
    """Colour a shape as a rounded solid under a light from the upper left. mask: L image at S x size."""
    m = np.asarray(mask, np.float32) / 255
    h = np.asarray(mask.filter(ImageFilter.GaussianBlur(bulge * S / 2.0)), np.float32) / 255 * 0.6 + \
        np.asarray(mask.filter(ImageFilter.GaussianBlur(bulge * S / 5.0)), np.float32) / 255 * 0.4
    gy, gx = np.gradient(h)
    k = bulge * S * 0.9
    lit = np.clip(0.55 + (gx + 1.2 * gy) * k * 0.55, 0, 1)
    spec = np.clip((gx + 1.2 * gy) * k - 0.42, 0, 1) ** 2 * gloss * 3
    a, b = np.array(dark, np.float32), np.array(light, np.float32)
    rgb = a + (b - a) * lit[..., None] + 255 * spec[..., None]
    return Image.fromarray(np.dstack([np.clip(rgb, 0, 255), 255 * m]).astype(np.uint8), "RGBA")


def canvas():
    return Image.new("RGBA", (G.PLAYER_W * S, G.PLAYER_H * S))


def fiddle(width, body, neck, varnish, dark, pin=0, bow_side=1):
    """A bowed instrument standing up, its lower edge on the floor line. width = the lower bout, body = its length."""
    im = canvas()
    cx, floor = G.PLAYER_W / 2.0, G.PLAYER_H - 18.0
    y1 = floor - pin
    y0 = y1 - body
    w = width / 2.0
    prof = [(0.0, 0.10), (0.02, 0.38), (0.09, 0.70), (0.19, 0.80), (0.29, 0.73), (0.355, 0.60), (0.37, 0.64), (0.42, 0.52), (0.50, 0.485),
            (0.58, 0.54), (0.635, 0.70), (0.65, 0.66), (0.72, 0.88), (0.82, 1.0), (0.92, 0.88), (0.98, 0.50), (1.0, 0.10)]
    side = smooth([(cx + w * q, y0 + t * body) for t, q in prof], 8)
    shape = side + [(2 * cx - x, y) for x, y in reversed(side)]
    mask = Image.new("L", im.size)
    ImageDraw.Draw(mask).polygon([(x * S, y * S) for x, y in shape], fill=255)
    im.alpha_composite(shaded(mask, varnish, dark, 0.35, max(4, width * 0.11)))
    d = ImageDraw.Draw(im)
    u = width / 62.0                                           # everything on the body scales with it
    edge = [(cx + (x - cx) * 0.93, y0 + body / 2 + (y - y0 - body / 2) * 0.965) for x, y in shape]
    d.line([(x * S, y * S) for x, y in edge + edge[:1]], fill=(46, 18, 10, 150), width=int(0.8 * S))          # purfling
    for q in (-1, 1):                                          # f-holes
        fx, fy = cx + q * 0.36 * w, y0 + 0.56 * body
        f = smooth([(fx - q * 3.2 * u, fy - 11 * u), (fx - q * 0.4 * u, fy - 12 * u), (fx + q * 0.2 * u, fy - 5 * u), (fx + q * 0.8 * u, fy + 4 * u), (fx + q * 1.4 * u, fy + 11 * u),
                    (fx + q * 4.4 * u, fy + 10 * u)], 8)
        d.line([(x * S, y * S) for x, y in f], fill=(24, 8, 8, 255), width=int(max(1.3, 1.9 * u) * S), joint="curve")
        for px, py in (f[0], f[-1]):
            r = 1.5 * u
            d.ellipse([(px - r) * S, (py - r) * S, (px + r) * S, (py + r) * S], fill=(24, 8, 8, 255))
    ny, nw = y0 - neck, 3.1 * u
    ebony, wood = (26, 20, 22, 255), tuple(int(v * 0.85) for v in varnish) + (255,)
    d.polygon([((cx - nw) * S, ny * S), ((cx + nw) * S, ny * S), ((cx + nw * 1.55) * S, (y0 + 0.40 * body) * S), ((cx - nw * 1.55) * S, (y0 + 0.40 * body) * S)], fill=ebony)
    by = y0 + 0.605 * body
    d.polygon([((cx - 8.5 * u) * S, (by + 1.6 * u) * S), ((cx - 6 * u) * S, (by - 2 * u) * S), ((cx + 6 * u) * S, (by - 2 * u) * S), ((cx + 8.5 * u) * S, (by + 1.6 * u) * S)], fill=(226, 190, 138, 255))
    d.polygon([((cx - 4.6 * u) * S, (by + 7 * u) * S), ((cx + 4.6 * u) * S, (by + 7 * u) * S), ((cx + 2 * u) * S, (y1 - 2 * u) * S), ((cx - 2 * u) * S, (y1 - 2 * u) * S)], fill=ebony)
    # peg box, scroll, pegs
    d.polygon([((cx - nw * 1.05) * S, ny * S), ((cx + nw * 1.05) * S, ny * S), ((cx + nw * 0.8) * S, (ny - 12 * u) * S), ((cx - nw * 0.8) * S, (ny - 12 * u) * S)], fill=wood)
    r = 4.0 * u
    d.ellipse([(cx - r) * S, (ny - 18 * u) * S, (cx + r) * S, (ny - 18 * u + 2 * r) * S], fill=wood)
    d.arc([(cx - r * .5) * S, (ny - 16 * u) * S, (cx + r * .5) * S, (ny - 16 * u + r) * S], 0, 300, fill=(52, 20, 10, 255), width=int(1.0 * S))
    for k, q in ((3.0, -1), (5.5, 1), (8.0, -1), (10.5, 1)):
        yy = ny - k * u
        d.line([(cx + q * nw * .7) * S, yy * S, (cx + q * (nw + 5.5 * u)) * S, (yy - 0.8 * u) * S], fill=ebony, width=int(1.9 * u * S))
    for k in range(4):
        q = (k - 1.5) / 1.5
        d.line([(cx + q * nw * .7) * S, ny * S, (cx + q * 5 * u) * S, (by - 2 * u) * S, (cx + q * 3.2 * u) * S, (by + 7.5 * u) * S], fill=(240, 232, 222, 200), width=max(1, int(0.55 * S)))
    if pin:
        d.line([cx * S, y1 * S, cx * S, floor * S], fill=(196, 190, 188, 255), width=int(1.8 * S))
    # the bow leans beside it
    bx0, by0, bx1, by1 = cx + bow_side * (w + 9), floor, cx + bow_side * (w * 0.62 + 9), max(12.0, y0 - neck * 0.35)
    d.line([bx0 * S, by0 * S, bx1 * S, by1 * S], fill=(112, 52, 28, 255), width=int(1.9 * S))
    d.line([(bx0 - bow_side * 3) * S, (by0 - 5) * S, (bx1 - bow_side * 1.5) * S, (by1 + 1) * S], fill=(236, 228, 214, 220), width=int(0.9 * S))
    d.rectangle([(min(bx0, bx0 - bow_side * 4)) * S, (by0 - 13) * S, (max(bx0, bx0 - bow_side * 4)) * S, (by0 - 6) * S], fill=ebony)
    return im


def horn():
    """A coiled horn, its bell to the lower right, on a stand."""
    im = canvas()
    cx, cy = G.PLAYER_W / 2.0 - 6, 82.0
    gold, shade = (246, 196, 96), (112, 62, 18)

    def tube(pts, w0, w1):
        m = Image.new("L", im.size)
        d = ImageDraw.Draw(m)
        for i, (x, y) in enumerate(pts):
            r = (w0 + (w1 - w0) * i / (len(pts) - 1.0)) / 2
            d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=255)
        im.alpha_composite(shaded(m, gold, shade, 0.7, max(2.5, (w0 + w1) / 3)))
    d = ImageDraw.Draw(im)
    floor = G.PLAYER_H - 18
    d.line([(cx + 4) * S, (cy + 20) * S, (cx + 4) * S, (floor - 12) * S], fill=(74, 70, 74, 255), width=int(2.6 * S))
    for q in (-20, 0, 20):
        d.line([(cx + 4) * S, (floor - 14) * S, (cx + 4 + q) * S, floor * S], fill=(74, 70, 74, 255), width=int(2.4 * S))
    arc = lambda r, a0, a1, n=160, ex=0, ey=0: [(cx + ex + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + ey + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]
    tube(arc(30, 200, 560), 4.6, 5.6)
    tube(arc(22, 20, 330, ex=-2, ey=1), 4.0, 4.4)
    tube(arc(13, -40, 250, ex=-2, ey=0), 3.6, 3.8)
    for k in range(3):                                         # the valves
        x = cx - 13 + 9 * k
        tube([(x, cy - 10), (x, cy + 9)], 6.6, 6.6)
        tube([(x, cy - 14), (x, cy - 12)], 4.4, 4.4)
    tube(smooth([(cx - 28, cy - 12), (cx - 34, cy - 26), (cx - 33, cy - 42)], 40), 3.2, 2.2)
    tube([(cx - 33, cy - 43), (cx - 33, cy - 48)], 4.6, 6.0)
    bell = smooth([(cx + 14, cy - 27), (cx + 31, cy - 12), (cx + 35, cy + 10), (cx + 30, cy + 32)], 40)
    tube(bell, 6.0, 22)
    m = Image.new("L", im.size)
    ex, ey = cx + 28, cy + 40
    ImageDraw.Draw(m).ellipse([(ex - 27) * S, (ey - 16) * S, (ex + 27) * S, (ey + 16) * S], fill=255)
    im.alpha_composite(shaded(m, gold, shade, 0.8, 6))
    d = ImageDraw.Draw(im)
    d.ellipse([(ex - 22) * S, (ey - 12) * S, (ex + 22) * S, (ey + 12) * S], fill=(96, 48, 14, 255))
    d.ellipse([(ex - 13) * S, (ey - 9) * S, (ex + 11) * S, (ey + 5) * S], fill=(38, 16, 8, 255))
    return im


def organ():
    """A small pipe organ: seven tin pipes in a wooden case."""
    im = canvas()
    cx, floor = G.PLAYER_W / 2.0, G.PLAYER_H - 18.0
    d = ImageDraw.Draw(im)
    case = Image.new("L", im.size)
    ImageDraw.Draw(case).rounded_rectangle([(cx - 48) * S, (floor - 52) * S, (cx + 48) * S, floor * S], 4 * S, fill=255)
    im.alpha_composite(shaded(case, (150, 82, 44), (62, 30, 16), 0.15, 8))
    heights = [70, 82, 95, 108, 95, 82, 70]
    for k, h in enumerate(heights):
        x = cx + (k - 3) * 13.2
        m = Image.new("L", im.size)
        dm = ImageDraw.Draw(m)
        top = floor - 46 - h
        dm.rectangle([(x - 5.4) * S, top * S, (x + 5.4) * S, (floor - 58) * S], fill=255)
        dm.ellipse([(x - 5.4) * S, (top - 2) * S, (x + 5.4) * S, (top + 2) * S], fill=255)
        dm.polygon([((x - 5.4) * S, (floor - 58.5) * S), ((x + 5.4) * S, (floor - 58.5) * S), ((x + 1.8) * S, (floor - 45) * S), ((x - 1.8) * S, (floor - 45) * S)], fill=255)
        im.alpha_composite(shaded(m, (232, 228, 236), (92, 86, 104), 0.5, 5))
        d = ImageDraw.Draw(im)
        d.ellipse([(x - 4.3) * S, (top - 1.4) * S, (x + 4.3) * S, (top + 1.4) * S], fill=(34, 26, 38, 255))
        my = floor - 68
        d.polygon([((x - 3.6) * S, my * S), ((x + 3.6) * S, my * S), ((x + 2.8) * S, (my + 4.5) * S), ((x - 2.8) * S, (my + 4.5) * S)], fill=(30, 22, 34, 255))
    d.rounded_rectangle([(cx - 48) * S, (floor - 49) * S, (cx + 48) * S, (floor - 43) * S], 2 * S, fill=(178, 104, 58, 255))
    # the keyboard
    kx0, kx1, ky = cx - 38, cx + 38, floor - 34
    d.rectangle([(kx0 - 2) * S, (ky - 2) * S, (kx1 + 2) * S, (ky + 13) * S], fill=(24, 12, 10, 255))
    n = 14
    for k in range(n):
        x = kx0 + k * (kx1 - kx0) / n
        d.rectangle([(x + 0.3) * S, ky * S, (x + (kx1 - kx0) / n - 0.3) * S, (ky + 11) * S], fill=(238, 230, 214, 255))
        if k % 7 in (0, 1, 3, 4, 5) and k < n - 1:
            xx = x + (kx1 - kx0) / n
            d.rectangle([(xx - 1.6) * S, ky * S, (xx + 1.6) * S, (ky + 6.5) * S], fill=(26, 20, 24, 255))
    for k in (-1, 1):
        d.rectangle([(cx + k * 30 - 7) * S, (floor - 15) * S, (cx + k * 30 + 7) * S, (floor - 5) * S], outline=(178, 104, 58, 255), width=S)
    return im


def singers():
    """Three singers in robes with their books, mouths open."""
    im = canvas()
    cx, floor = G.PLAYER_W / 2.0, G.PLAYER_H - 18.0
    people = [(-31, 0.90, (214, 154, 118), (46, 28, 24), 0), (31, 0.90, (120, 74, 52), (22, 16, 18), 1), (0, 1.06, (236, 188, 156), (142, 74, 36), 2)]
    for ox, k, skin, hair, style in people:
        x, top = cx + ox, floor - 124 * k
        robe = Image.new("L", im.size)
        pts = smooth([(x, top + 26 * k), (x + 17 * k, top + 33 * k), (x + 22 * k, top + 56 * k), (x + 21 * k, floor - 20), (x + 24 * k, floor)], 12)
        ImageDraw.Draw(robe).polygon([(a * S, b * S) for a, b in pts + [(2 * x - a, b) for a, b in reversed(pts)]], fill=255)
        im.alpha_composite(shaded(robe, (150, 52, 92), (54, 14, 40), 0.12, 8))
        d = ImageDraw.Draw(im)
        for q in (-11, -4, 5, 12):
            d.line([(x + q * k) * S, (top + 82 * k) * S, (x + q * 1.25 * k) * S, (floor - 1) * S], fill=(48, 12, 34, 130), width=int(1.4 * S))
        d.polygon([((x - 9 * k) * S, (top + 28 * k) * S), ((x + 9 * k) * S, (top + 28 * k) * S), (x * S, (top + 48 * k) * S)], fill=(240, 228, 208, 255))
        neck = Image.new("L", im.size)
        ImageDraw.Draw(neck).rectangle([(x - 4 * k) * S, (top + 18 * k) * S, (x + 4 * k) * S, (top + 31 * k) * S], fill=255)
        im.alpha_composite(shaded(neck, tuple(int(v * .8) for v in skin), tuple(int(v * .5) for v in skin), 0, 4))
        d = ImageDraw.Draw(im)
        if style:                                              # hair behind the head
            r = 14.5 * k if style == 1 else 13 * k
            d.ellipse([(x - r) * S, (top - 3 * k) * S, (x + r) * S, (top + (26 if style == 1 else 27) * k) * S], fill=hair + (255,))
        head = Image.new("L", im.size)
        ImageDraw.Draw(head).ellipse([(x - 9.6 * k) * S, top * S, (x + 9.6 * k) * S, (top + 25 * k) * S], fill=255)
        im.alpha_composite(shaded(head, skin, tuple(int(v * .5) for v in skin), 0.12, 6))
        d = ImageDraw.Draw(im)
        d.chord([(x - 10.4 * k) * S, (top - 2 * k) * S, (x + 10.4 * k) * S, (top + 17 * k) * S], 188, 352, fill=hair + (255,))
        for q in (-1, 1):
            d.arc([(x + q * 4 * k - 2.2 * k) * S, (top + 9.5 * k) * S, (x + q * 4 * k + 2.2 * k) * S, (top + 13 * k) * S], 20, 160, fill=(40, 18, 18, 255), width=int(1.0 * S))
        d.ellipse([(x - 2.5 * k) * S, (top + 15 * k) * S, (x + 2.5 * k) * S, (top + 21.5 * k) * S], fill=(66, 12, 20, 255))
        by = top + 62 * k                                       # the book, open, and two hands
        d.polygon([((x - 14 * k) * S, (by - 3 * k) * S), (x * S, by * S), (x * S, (by + 15 * k) * S), ((x - 14 * k) * S, (by + 11 * k) * S)], fill=(248, 240, 224, 255))
        d.polygon([((x + 14 * k) * S, (by - 3 * k) * S), (x * S, by * S), (x * S, (by + 15 * k) * S), ((x + 14 * k) * S, (by + 11 * k) * S)], fill=(224, 212, 194, 255))
        for q in (-1, 1):
            d.ellipse([(x + q * 14 * k - 3 * k) * S, (by + 4 * k) * S, (x + q * 14 * k + 3 * k) * S, (by + 10 * k) * S], fill=skin + (255,))
    return im


def player(k):
    if k == 0:
        return fiddle(46, 76, 40, (226, 116, 48), (98, 30, 12))
    if k == 1:
        return fiddle(52, 86, 44, (190, 84, 42), (76, 22, 14))
    if k == 2:
        return fiddle(66, 104, 34, (204, 98, 36), (84, 28, 10), pin=12)
    return (horn, organ, singers)[k - 3]()


def player_strip(k):
    """A player from resting in the dark to fully lit, GLOWS frames: its light from above, a pool on the floor."""
    n = panel.GLOWS
    w, h = G.PLAYER_W, G.PLAYER_H
    art = player(k).resize((w, h), Image.LANCZOS)
    px = np.asarray(art, np.float32) / 255
    alpha = px[..., 3:]
    rgb = px[..., :3]
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    dx = np.abs(xx - w / 2.0)
    half = 16 + 40 * yy / h
    cone = np.clip(1 - dx / half, 0, 1) ** 1.3 * np.clip(yy / 26, 0, 1) * np.clip((h - 14 - yy) / 26, 0, 1) * (0.30 + 0.25 * yy / h)
    pool = np.clip(1 - np.sqrt((dx / 56) ** 2 + ((yy - (h - 16)) / 9.5) ** 2), 0, 1) ** 0.8 * 0.75
    shadow = np.clip(1 - np.sqrt((dx / 34) ** 2 + ((yy - (h - 17)) / 5.0) ** 2), 0, 1) * 0.85
    edge = np.clip(np.minimum(xx, w - 1 - xx) / 5.0, 0, 1)
    beam = np.clip(cone + pool, 0, 0.8) * edge
    light = np.array(GLOW, np.float32) / 255
    halo = np.asarray(Image.fromarray((alpha[..., 0] * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(6)), np.float32) / 255 * edge
    frames = []
    for f in range(n):
        g = f / (n - 1.0)
        back_a = np.clip(beam * g * 0.85 + halo * g * 0.18, 0, 1)
        back_a = np.maximum(back_a, shadow * 0.6 * (1 - g))
        back = light * np.clip(beam * g * 2 + 0.05, 0, 1)[..., None]
        tint = np.array([0.40, 0.30, 0.46], np.float32) * (1 - g) + np.array([1.12, 1.02, 1.06], np.float32) * g
        body = np.clip(rgb * tint * (0.62 + 0.38 * g), 0, 1)
        a = alpha[..., 0] + back_a * (1 - alpha[..., 0])
        out = (body * alpha + back * (back_a * (1 - alpha[..., 0]))[..., None]) / np.maximum(a, 1e-4)[..., None]
        frames.append(Image.fromarray(np.clip(np.dstack([out, a]) * 255, 0, 255).astype(np.uint8), "RGBA"))
    return strip(frames)


def velvet(w, h, folds, seed=0.0, deep=(34, 6, 26), high=(150, 30, 92)):
    """Hanging velvet: soft uneven folds, dark in the valleys, a bright nap on the shoulders."""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u = xx / w * folds + 0.10 * np.sin(yy / h * 2.6 + seed) + 0.16 * np.sin(xx / w * 5.1 + seed)
    r = 0.5 + 0.5 * np.sin(2 * np.pi * u)
    v = 0.12 + 0.55 * r ** 2.2 + 0.30 * np.clip(np.sin(2 * np.pi * u + 1.1), 0, 1) ** 8
    rng = np.random.default_rng(5)
    v = v * (0.96 + 0.08 * rng.random((h, w), np.float32))
    a, b = np.array(deep, np.float32), np.array(high, np.float32)
    return np.clip(a + (b - a) * v[..., None], 0, 255)


def stage_field():
    """The empty theatre: back wall, floor, the side curtains, the valance with its gold fringe, captions."""
    x0, y0, x1, y1 = G.LAMP_GLASS
    w, h = x1 - x0, y1 - y0
    wall = 376                                                # below it: the orchestra pit with the meters
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u = (xx - w / 2) / (w / 2)
    glow = np.clip(1 - np.sqrt((u / 1.05) ** 2 + ((yy - 190) / 230) ** 2), 0, 1)
    rgb = np.array([15, 8, 15], np.float32) + np.array([44, 16, 40], np.float32) * glow[..., None]
    back = velvet(w, h, 17, 1.7, (14, 5, 13), (52, 14, 38))
    rgb = np.where((yy < 236)[..., None], 0.35 * rgb + 0.65 * back * (0.45 + 0.75 * glow[..., None]), rgb)
    for top, bottom in ((206, 238), (330, wall)):              # two boards: the risers at the back and the front
        t = (yy >= top) & (yy < bottom)
        line = 0.80 + 0.20 * (np.abs(((xx - w / 2) / (0.62 + 0.38 * (yy - top + 70) / 110)) % 30 - 15) > 1.0)
        wood = np.array([92, 48, 30], np.float32) * (0.50 + 0.45 * (yy - top)[..., None] / 40) * line[..., None] * (0.50 + 0.6 * glow[..., None])
        rgb = np.where(t[..., None], wood, rgb)
        rgb = np.where(((yy >= bottom) & (yy < bottom + 5))[..., None], np.array([30, 14, 12], np.float32), rgb)
    rgb = np.where((yy >= wall + 5)[..., None], np.array([12, 7, 12], np.float32), rgb)
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8)).convert("RGBA")
    # side curtains, drawn back
    big = 3
    for side in (0, 1):
        cw = 46
        cloth = Image.fromarray(velvet(cw, wall, 3.2, 0.6 + side).astype(np.uint8)).convert("RGBA")
        m = Image.new("L", (cw * big, wall * big))
        pts = smooth([(40, 0), (37, 80), (28, 190), (13, 246), (17, 262), (22, 320), (24, wall)], 14)
        ImageDraw.Draw(m).polygon([(0, 0)] + [(x * big, y * big) for x, y in pts] + [(0, wall * big)], fill=255)
        cloth.putalpha(m.resize((cw, wall), Image.LANCZOS))
        d = ImageDraw.Draw(cloth)
        d.line([(0, 248), (8, 254), (15, 253)], fill=(222, 172, 84, 255), width=4)
        d.line([(9, 256), (8, 272)], fill=(222, 172, 84, 255), width=5)
        if side:
            cloth = cloth.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        im.alpha_composite(cloth, (w - cw if side else 0, 0))
    # the valance: three swags with a gold fringe
    vh = 40
    cloth = Image.fromarray(velvet(w, vh, 21, 0.2, (42, 8, 32), (166, 36, 102)).astype(np.uint8)).convert("RGBA")
    m = Image.new("L", (w * big, vh * big))
    edge = [(x, 22 + 13 * abs(math.sin(math.pi * x * 3 / w)) ** 0.8) for x in range(w + 1)]
    ImageDraw.Draw(m).polygon([(0, 0)] + [(x * big, y * big) for x, y in edge] + [(w * big, 0)], fill=255)
    cloth.putalpha(m.resize((w, vh), Image.LANCZOS))
    im.alpha_composite(cloth)
    d = ImageDraw.Draw(im)
    for x, y in edge[::3]:
        d.line([x, y - 1, x, y + 5], fill=(214, 164, 82, 255) if x % 2 else (176, 124, 56, 255), width=2)
    # the pit: captions
    for k, s in enumerate(("STR", "CHO", "SOLO", "BASS")):
        text(im, (24, G.METER_Y + G.METER_PITCH * k + G.METER_H / 2), s, 20, CAPTION, "lm", track=1.4)
    d.ellipse(turn_box(), outline=(92, 58, 86, 255), width=2)
    return im


def turn_box():
    cx, cy = G.TURN_X + G.TURN_W / 2.0, G.TURN_Y + G.TURN_H / 2.0
    return [cx - 48, cy - 32, cx + 48, cy + 32]


def turn_strip():
    """The ensemble: three delay lines a third of a turn apart, going round like dancers, the front one biggest."""
    w, h = G.TURN_W, G.TURN_H
    frames = []
    for f in range(panel.TURNS):
        im = Image.new("RGBA", (w * S, h * S))
        dots = []
        for k in range(3):
            a = 2 * math.pi * (f / float(panel.TURNS) + k / 3.0)
            dots.append((math.sin(a), w / 2.0 + 48 * math.cos(a), h / 2.0 + 32 * math.sin(a), k))
        for z, x, y, k in sorted(dots):
            r = 8.0 + 3.0 * z
            col = [(244, 178, 232), (238, 74, 70), (236, 188, 110)][k]
            halo = Image.new("RGBA", im.size)
            ImageDraw.Draw(halo).ellipse([(x - r * 1.5) * S, (y - r * 1.5) * S, (x + r * 1.5) * S, (y + r * 1.5) * S], fill=col + (90,))
            im.alpha_composite(halo.filter(ImageFilter.GaussianBlur(3 * S)))
            m = Image.new("L", im.size)
            ImageDraw.Draw(m).ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=255)
            im.alpha_composite(shaded(m, col, tuple(int(v * .45) for v in col), 0.6, r * 0.7))
        frames.append(im.resize((w, h), Image.LANCZOS))
    return strip(frames)


def meter_strip():
    """A section's loudness: eleven lamps, sixteen frames."""
    w, h, n = G.METER_W, G.METER_H, 11
    seg = w / float(n)
    frames = []
    for f in range(panel.METERS):
        lit = f / (panel.METERS - 1.0) * n
        im = Image.new("RGBA", (w * S, h * S))
        d = ImageDraw.Draw(im)
        for k in range(n):
            q = min(1.0, max(0.0, lit - k))
            on = GLOW if k < n - 2 else (246, 96, 84)
            col = tuple(int(a + (b - a) * q) for a, b in zip(UNLIT, on))
            d.rounded_rectangle([(k * seg + 1.5) * S, 1 * S, ((k + 1) * seg - 1.5) * S, (h - 1) * S], 2 * S, fill=col + (255,))
        frames.append(im.resize((w, h), Image.LANCZOS))
    return strip(frames)


def bar_strip():
    """One band pair of the voice: eleven lamps upwards, twelve frames."""
    w, h, n = G.BAR_W, G.BAR_H, panel.BARS - 1
    seg = h / float(n)
    frames = []
    for f in range(panel.BARS):
        im = Image.new("RGBA", (w * S, h * S))
        d = ImageDraw.Draw(im)
        for k in range(n):
            t = k / (n - 1.0)
            on = tuple(int(a + (b - a) * t) for a, b in zip((206, 116, 196), (255, 214, 244)))
            y1 = h - k * seg
            d.rounded_rectangle([1.5 * S, (y1 - seg + 1.8) * S, (w - 1.5) * S, (y1 - 1.8) * S], 3 * S, fill=(on if k < f else UNLIT) + (255,))
        frames.append(im.resize((w, h), Image.LANCZOS))
    return strip(frames)


def mic_strip():
    """A stage microphone whose grille lights up with the voice that arrives."""
    w, h, n = G.MIC_W, G.MIC_H, panel.METERS
    base = Image.new("RGBA", (w * S, h * S))
    cx = w / 2.0
    stem = Image.new("L", base.size)
    d = ImageDraw.Draw(stem)
    d.rectangle([(cx - 2) * S, 74 * S, (cx + 2) * S, 140 * S], fill=255)
    d.rounded_rectangle([(cx - 20) * S, 138 * S, (cx + 20) * S, 147 * S], 4 * S, fill=255)
    d.rounded_rectangle([(cx - 13) * S, 60 * S, (cx + 13) * S, 76 * S], 5 * S, fill=255)
    base.alpha_composite(shaded(stem, (206, 200, 206), (72, 66, 74), 0.5, 5))
    head = Image.new("L", base.size)
    ImageDraw.Draw(head).rounded_rectangle([(cx - 22) * S, 4 * S, (cx + 22) * S, 64 * S], 20 * S, fill=255)
    frames = []
    for f in range(n):
        g = f / (n - 1.0)
        im = Image.new("RGBA", base.size)
        if g:
            halo = Image.new("RGBA", base.size)
            ImageDraw.Draw(halo).rounded_rectangle([(cx - 23) * S, 3 * S, (cx + 23) * S, 65 * S], 20 * S, fill=GLOW + (int(150 * g),))
            im.alpha_composite(halo.filter(ImageFilter.GaussianBlur(5 * S)))
        im.alpha_composite(base)
        lo = tuple(int(a + (b - a) * g) for a, b in zip((82, 76, 84), (236, 150, 220)))
        im.alpha_composite(shaded(head, tuple(min(255, int(v * 1.35)) for v in lo), tuple(int(v * .4) for v in lo), 0.5, 9))
        d = ImageDraw.Draw(im)
        for k in range(7):
            y = 12 + 7.2 * k
            half = 22 * math.sqrt(max(0.0, 1 - (max(0.0, 22 - y, y - 46) / 22) ** 2)) - 1.5
            d.line([(cx - half) * S, y * S, (cx + half) * S, y * S], fill=(26, 18, 26, 255), width=int(2.2 * S))
        d.rectangle([(cx - 2.2) * S, 6 * S, (cx + 2.2) * S, 62 * S], fill=tuple(min(255, int(v * 1.2)) for v in lo) + (255,))
        frames.append(im.resize((w, h), Image.LANCZOS))
    return strip(frames)


def voice_field():
    """The voice window, empty: the captions under the bars."""
    x0, y0, x1, y1 = G.VOICE_GLASS
    im = Image.new("RGBA", (x1 - x0, y1 - y0))
    for k, s in enumerate(("200", "330", "550", "900", "1.5k", "2.5k", "4k", "7k")):
        text(im, (G.BAR_X + G.BAR_PITCH * k + G.BAR_W / 2.0, G.BAR_Y + G.BAR_H + 20), s, 20, CAPTION, "mm")
    text(im, (G.MIC_X + G.MIC_W / 2.0, G.BAR_Y + G.BAR_H + 20), "MIC", 20, CAPTION, "mm", track=1.2)
    return im


# ---- small pictures of the choices ------------------------------------------------------------------------------
def _rand(i):
    x = (i * 2654435761 + 12345) & 0xffffffff
    x ^= x >> 16; x = (x * 0x7feb352d) & 0xffffffff; x ^= x >> 15
    return (x & 0xffff) / 32767.5 - 1


def curve_icon(ys, size, colour, steps=False):
    s = 4
    im = Image.new("RGBA", (size * s, size * s))
    d = ImageDraw.Draw(im)
    n = len(ys)
    lo, hi = min(min(ys), 0), max(max(ys), 1e-6)
    pad = 8 * s
    pts = [(pad + i * (size * s - 2 * pad) / (n - 1), size * s - pad - (y - lo) / (hi - lo) * (size * s - 2 * pad)) for i, y in enumerate(ys)]
    if steps:
        pts = [q for a, b in zip(pts, pts[1:]) for q in (a, (b[0], a[1]))] + [pts[-1]]
    d.line(pts, fill=colour + (255,), width=int(2.2 * s), joint="curve")
    return im.resize((size, size), Image.Resampling.LANCZOS)


def icons(kind, size, colour):
    """A film strip of pictures, one per choice of the parameter `kind`."""
    f = []
    m = 64
    if kind == "lshape":
        tri = lambda p: 4 * p if p < 0.25 else 2 - 4 * p if p < 0.75 else 4 * p - 4
        f = [curve_icon([math.sin(2 * math.pi * i / m) for i in range(m + 1)], size, colour),
             curve_icon([tri(i / m) for i in range(m + 1)], size, colour),
             curve_icon([1 - 2 * ((2 * i / m) % 1) for i in range(m + 1)], size, colour),
             curve_icon([1.0 if (2 * i / m) % 1 < 0.5 else -1.0 for i in range(m + 1)], size, colour),
             curve_icon([_rand(k + 3) for k in range(7)], size, colour, steps=True),
             curve_icon([sum(math.sin(2 * math.pi * (a * i / m + b)) * c for a, b, c in ((1, .1, .6), (2.3, .4, .3), (3.7, .7, .2))) for i in range(m + 1)], size, colour)]
    return strip(f)


# ---- the Sounds mode tile ------------------------------------------------------------------------------------------
def tile_art(w=810, h=330):
    """Background for the Sounds mode tile: the velvet curtain under orchid light, with its gold fringe."""
    cloth = velvet(w, h, 15, 0.4, (44, 8, 36), (188, 60, 140))
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    light = 0.62 + 0.55 * np.clip(1 - np.sqrt(((xx / w - 0.5) / 0.62) ** 2 + ((yy / h - 0.45) / 0.85) ** 2), 0, 1)
    im = Image.fromarray(np.clip(cloth * light[..., None], 0, 255).astype(np.uint8), "RGB")
    d = ImageDraw.Draw(im)
    for x in range(0, w, 6):
        d.line([x, h - 26, x, h - 4], fill=(222, 172, 88) if x % 12 else (170, 118, 52), width=4)
    d.rectangle([0, h - 32, w, h - 24], fill=(232, 186, 104))
    return im
