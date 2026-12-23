"""The page of the companion effect Velvetz Mic: the same black panel and velvet, one microphone in its light.

    python tools/mic_page.py        writes "Velvetz Mic/assets/mic_page.png" and "mic_lamp.png" (two frames: Send off, on)

Drawn from code (Pillow + NumPy) with tools/art.py; the wood comes from the baked plates.
"""
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import art
import gc_mark

ROOT = Path(__file__).resolve().parents[1]
W, H = 1280, 628
STAGE = (372, 26, 1226, 602)
MIC = (300, 430)                                              # the lamp picture
MIC_AT = (STAGE[0] + (STAGE[2] - STAGE[0]) // 2 - MIC[0] // 2, 62)
S = 3


def panel():
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    v = 1.10 - 0.28 * yy / H - 0.10 * xx / W + 0.012 * np.random.default_rng(3).standard_normal((H, W))
    im = Image.fromarray(np.clip(np.array([43, 40, 43], np.float32) * v[..., None], 0, 255).astype(np.uint8)).convert("RGBA")
    plate = Image.open(ROOT / "tools/chassis/plate_play.png").convert("RGBA")
    im.paste(plate.crop((0, 0, 18, H)), (0, 0))
    im.paste(plate.crop((1244, 0, 1280, H)), (1244, 0))
    return im


def stage(w, h):
    """An empty stage: the curtain behind, drawn-back curtains at the sides, boards, a dark strip for the words."""
    floor, pit = h - 178, h - 116
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u = (xx - w / 2) / (w / 2)
    glow = np.clip(1 - np.sqrt((u / 0.75) ** 2 + ((yy - floor * 0.55) / (h * 0.62)) ** 2), 0, 1)
    rgb = art.velvet(w, h, 23, 1.7, (16, 5, 14), (78, 20, 56)) * (0.35 + 0.95 * glow[..., None])
    line = 0.80 + 0.20 * (np.abs(((xx - w / 2) / (0.55 + 0.45 * (yy - floor + 40) / 110)) % 58 - 29) > 1.4)
    wood = np.array([104, 54, 32], np.float32) * ((0.45 + 0.5 * (yy - floor) / 62) * line * (0.35 + 0.9 * glow))[..., None]
    pool = np.clip(1 - np.sqrt((u / 0.30) ** 2 + ((yy - floor - 30) / 24) ** 2), 0, 1) ** 0.8
    wood = wood + np.array(art.GLOW, np.float32) * (0.45 * pool)[..., None]
    rgb = np.where((yy >= floor)[..., None], wood, rgb)
    beam = np.clip(1 - np.abs(xx - w / 2) / (34 + 150 * yy / h), 0, 1) ** 1.4 * (yy < floor + 30) * 0.20
    rgb = rgb + np.array(art.GLOW, np.float32) * beam[..., None]
    rgb = np.where((yy >= pit)[..., None], np.array([12, 7, 12], np.float32), rgb)
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8)).convert("RGBA")
    for side in (0, 1):
        cw = 132
        cloth = Image.fromarray(art.velvet(cw, pit, 4.2, 0.6 + side).astype(np.uint8)).convert("RGBA")
        m = Image.new("L", (cw * S, pit * S))
        pts = art.smooth([(118, 0), (108, 90), (82, 200), (40, 268), (48, 288), (66, 360), (72, pit)], 16)
        ImageDraw.Draw(m).polygon([(0, 0)] + [(x * S, y * S) for x, y in pts] + [(0, pit * S)], fill=255)
        cloth.putalpha(m.resize((cw, pit), Image.LANCZOS))
        rope = Image.new("RGBA", (cw * S, pit * S))
        d = ImageDraw.Draw(rope)
        d.line([(0, 268 * S), (24 * S, 279 * S), (43 * S, 277 * S)], fill=(222, 172, 84, 255), width=8 * S, joint="curve")
        d.line([(28 * S, 280 * S), (26 * S, 318 * S)], fill=(222, 172, 84, 255), width=11 * S)
        cloth.alpha_composite(rope.resize((cw, pit), Image.LANCZOS))
        im.alpha_composite(cloth.transpose(Image.Transpose.FLIP_LEFT_RIGHT) if side else cloth, (w - cw if side else 0, 0))
    vh = 74
    cloth = Image.fromarray(art.velvet(w, vh, 34, 0.2, (42, 8, 32), (166, 36, 102)).astype(np.uint8)).convert("RGBA")
    edge = [(x, 34 + 26 * abs(math.sin(math.pi * x * 5 / w)) ** 0.8) for x in range(w + 1)]
    m = Image.new("L", (w * S, vh * S))
    ImageDraw.Draw(m).polygon([(0, 0)] + [(x * S, y * S) for x, y in edge] + [(w * S, 0)], fill=255)
    cloth.putalpha(m.resize((w, vh), Image.LANCZOS))
    im.alpha_composite(cloth)
    d = ImageDraw.Draw(im)
    for x, y in edge[::4]:
        d.line([x, y - 2, x, y + 8], fill=(222, 172, 88, 255) if x % 8 else (170, 118, 52, 255), width=3)
    return im


def microphone(g):
    """The stage microphone, its grille dark (g = 0) or lit (g = 1)."""
    w, h = MIC
    im = Image.new("RGBA", (w * S, h * S))
    cx = w / 2.0
    k = lambda *v: [q * S for q in v]
    if g:
        halo = Image.new("RGBA", im.size)
        ImageDraw.Draw(halo).rounded_rectangle(k(cx - 62, 18, cx + 62, 196), 60 * S, fill=art.GLOW + (170,))
        im.alpha_composite(halo.filter(ImageFilter.GaussianBlur(20 * S)))
    metal = Image.new("L", im.size)
    d = ImageDraw.Draw(metal)
    d.rectangle(k(cx - 5, 216, cx + 5, h - 30), fill=255)
    d.rounded_rectangle(k(cx - 9, 300, cx + 9, 330), 4 * S, fill=255)
    im.alpha_composite(art.shaded(metal, (212, 206, 212), (66, 60, 68), 0.6, 8))
    base = Image.new("L", im.size)
    ImageDraw.Draw(base).ellipse(k(cx - 66, h - 42, cx + 66, h - 12), fill=255)
    im.alpha_composite(art.shaded(base, (120, 114, 122), (34, 30, 36), 0.4, 9))
    collar = Image.new("L", im.size)
    ImageDraw.Draw(collar).rounded_rectangle(k(cx - 34, 184, cx + 34, 226), 13 * S, fill=255)
    im.alpha_composite(art.shaded(collar, (212, 206, 212), (66, 60, 68), 0.6, 12))
    lo = tuple(int(a + (b - a) * g) for a, b in zip((112, 104, 114), (240, 158, 224)))
    head = Image.new("L", im.size)
    ImageDraw.Draw(head).rounded_rectangle(k(cx - 58, 20, cx + 58, 194), 56 * S, fill=255)
    im.alpha_composite(art.shaded(head, tuple(min(255, int(v * 1.3)) for v in lo), tuple(int(v * .38) for v in lo), 0.6, 26))
    d = ImageDraw.Draw(im)
    for i in range(11):
        y = 34 + 14.6 * i
        half = 58 * math.sqrt(max(0.0, 1 - (max(0.0, 76 - y, y - 138) / 58) ** 2)) - 5
        d.line(k(cx - half, y, cx + half, y), fill=(22, 14, 22, 255), width=int(5.2 * S))
    for x in (-24, 0, 24):
        bar = Image.new("L", im.size)
        top = 22 if x == 0 else 30
        ImageDraw.Draw(bar).rounded_rectangle(k(cx + x - 4.5, top, cx + x + 4.5, 214 - top), 4 * S, fill=255)
        im.alpha_composite(art.shaded(bar, (236, 230, 236), (120, 110, 122), 0.6, 5))
    band = Image.new("L", im.size)
    ImageDraw.Draw(band).rounded_rectangle(k(cx - 60, 98, cx + 60, 116), 5 * S, fill=255)
    im.alpha_composite(art.shaded(band, (236, 230, 236), (120, 110, 122), 0.6, 8))
    return im.resize((w, h), Image.LANCZOS)


def main():
    out = ROOT / "Velvetz Mic/assets"
    out.mkdir(exist_ok=True)
    im = panel()
    d = ImageDraw.Draw(im)
    x0, y0, x1, y1 = STAGE
    d.rounded_rectangle([x0 - 9, y0 - 9, x1 + 9, y1 + 9], 8, fill=(84, 82, 84, 255), outline=(150, 146, 150, 255), width=2)
    im.alpha_composite(stage(x1 - x0, y1 - y0), (x0, y0))
    cx = (x0 + x1) / 2
    for k, s in enumerate(("Insert this on the track your microphone comes in on, monitoring on.",
                           "Then open Velvetz, page VOICE, raise Level and hold a chord.",
                           "Thru lets you hear the dry voice too. Send off mutes it to Velvetz.")):
        art.text(im, (cx, y1 - 94 + 34 * k), s, 23, (222, 184, 214), "mm")
    gc_mark.stamp(im, 40, 500, 118, (238, 229, 210))
    art.text(im, (42, 574), "VELVETZ MIC", 32, (238, 229, 210), "lm", track=1.6)
    im.convert("RGB").save(out / "mic_page.png", optimize=True)
    art.strip([microphone(0.0), microphone(1.0)]).save(out / "mic_lamp.png", optimize=True)


if __name__ == "__main__":
    main()
