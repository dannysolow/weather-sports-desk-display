#!/usr/bin/env python3
"""Draws the welcome splash illustration and writes it as an LVGL image.

    python3 tools/gen_splash.py [preview.png]

Writes components/ui/splash_img.c (800x480 RGB565, about 750 KB of flash).
Needs Pillow and numpy. The firmware draws the text and the team logos on top of
this picture, so the wording can change without regenerating it.

The scene: dusk on the 18th green. The flag on a lit green with a bunker, the
fairway running back to it, and the clubhouse windows glowing in front of a tree
line, with the sun going down behind it. Dark sky at the top left keeps the welcome
text readable; the dark rough along the bottom holds the logos.
"""
import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 800, 480
SS = 3                      # supersampling for smooth edges
HORIZON = 300               # y where the tree line meets the ground
SUN = (640, 292)
GREEN = (575, 352)          # centre of the putting green
PIN = (606, 350)            # where the flagstick meets the green

def lerp(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))

def gradient(stops, n):
    out = np.zeros((n, 3), np.float32)
    for y in range(n):
        t = y / (n - 1)
        for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
            if t0 <= t <= t1:
                out[y] = lerp(c0, c1, (t - t0) / (t1 - t0))
                break
    return out

def sky():
    # Night blue at the top (the UI's background colour) to a dusk glow low down.
    stops = [(0.00, (11, 15, 24)), (0.42, (20, 30, 62)), (0.66, (70, 58, 110)),
             (0.83, (176, 92, 104)), (0.94, (240, 146, 92)), (1.00, (255, 196, 128))]
    col = gradient(stops, HORIZON + 1)
    img = np.zeros((H, W, 3), np.float32)
    img[:HORIZON + 1] = col[:, None, :]
    img[HORIZON + 1:] = col[-1]
    yy, xx = np.mgrid[0:H, 0:W]
    d = np.hypot((xx - SUN[0]) / 1.9, yy - SUN[1])
    glow = (np.exp(-(d / 140.0) ** 2) * 0.6)[..., None]
    return img * (1 - glow) + np.array([255, 200, 130], np.float32) * glow

def stars(img):
    rnd = random.Random(42)
    pil = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(pil)
    for _ in range(120):
        x, y = rnd.randrange(W), rnd.randrange(int(HORIZON * 0.5))
        fade = 1 - y / (HORIZON * 0.5)
        b = int(100 + 140 * fade * rnd.random())
        r = 1.5 if rnd.random() < 0.08 else 0.8
        d.ellipse([x - r, y - r, x + r, y + r], fill=(b, b, min(255, b + 20)))
    return np.asarray(pil, np.float32)

def big_layer():
    return Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))

def S(pts):
    return [(x * SS, y * SS) for x, y in pts]

def ell(d, cx, cy, rx, ry, fill):
    d.ellipse(S([(cx - rx, cy - ry), (cx + rx, cy + ry)]), fill=fill)

def clouds():
    # A few long dusk clouds lit from below, right of the text.
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    rnd = random.Random(11)
    for cx, cy, w, col in [(690, 120, 170, (122, 82, 120)), (520, 236, 170, (196, 108, 106)),
                           (735, 252, 120, (226, 132, 104))]:
        for _ in range(9):
            x = cx + rnd.uniform(-w / 2, w / 2)
            y = cy + rnd.uniform(-4, 4)
            rw, rh = rnd.uniform(w * 0.18, w * 0.34), rnd.uniform(5, 10)
            d.ellipse([x - rw, y - rh, x + rw, y + rh], fill=col + (200,))
        under = tuple(int(v) for v in lerp(col, (255, 196, 140), 0.5))
        d.ellipse([cx - w * 0.42, cy + 3, cx + w * 0.42, cy + 9], fill=under + (150,))
    return lay.filter(ImageFilter.GaussianBlur(2.2))

def sun_disc():
    lay = big_layer()
    d = ImageDraw.Draw(lay)
    ell(d, SUN[0], SUN[1], 30, 30, (255, 236, 196, 255))
    return lay

def tree_line(d):
    """Far trees across the width: round crowns with a few pines, dusk purple."""
    rnd = random.Random(5)
    col = (52, 40, 74, 255)
    d.rectangle(S([(0, HORIZON - 6), (W, HORIZON + 30)]), fill=col)
    x = -10
    while x < W + 10:
        if rnd.random() < 0.22:  # pine
            h = rnd.uniform(34, 56)
            w = h * 0.32
            d.polygon(S([(x - w, HORIZON), (x, HORIZON - h), (x + w, HORIZON)]), fill=col)
            x += w * 1.4
        else:
            r = rnd.uniform(12, 22)
            top = HORIZON - rnd.uniform(14, 30)
            ell(d, x, top, r, r * 0.9, col)
            ell(d, x - r * 0.6, top + r * 0.5, r * 0.8, r * 0.7, col)
            d.rectangle(S([(x - r, top), (x + r, HORIZON + 4)]), fill=col)
            x += r * 1.3

def clubhouse(d, windows):
    """Low clubhouse with a pitched roof and a cupola, left of centre, windows lit."""
    col = (30, 24, 46, 255)
    x0, x1, base = 232, 388, HORIZON + 14
    eave = base - 34
    d.rectangle(S([(x0, eave), (x1, base)]), fill=col)
    d.polygon(S([(x0 - 10, eave + 2), (x0 + 26, eave - 22), (x1 - 26, eave - 22), (x1 + 10, eave + 2)]), fill=col)
    cx = (x0 + x1) / 2
    d.rectangle(S([(cx - 9, eave - 40), (cx + 9, eave - 20)]), fill=col)
    d.polygon(S([(cx - 13, eave - 40), (cx, eave - 52), (cx + 13, eave - 40)]), fill=col)
    d.line(S([(cx, eave - 52), (cx, eave - 60)]), fill=col, width=int(1.5 * SS))
    lit = (255, 206, 128, 255)
    for i in range(7):
        wx = x0 + 14 + i * 20
        d.rectangle(S([(wx, eave + 10), (wx + 9, eave + 22)]), fill=lit)
        windows.append((wx + 4.5, eave + 16))
    d.rectangle(S([(cx - 4, eave - 36), (cx + 4, eave - 26)]), fill=lit)

def flag(lay):
    d = ImageDraw.Draw(lay)
    px, py = PIN
    top = py - 104
    d.line(S([(px, py), (px, top)]), fill=(236, 230, 220, 255), width=int(2.2 * SS))
    # Pennant waving a little, with the hole number.
    pts = []
    for i in range(13):
        t = i / 12
        pts.append((px + 1 + 46 * t, top + 2 + 4 * math.sin(t * 3.1) + 13 * t))
    bot = [(x - 2 * t, y + 30 - 13 * t) for (x, y), t in zip(pts, np.linspace(0, 1, 13))]
    poly = pts + [(pts[-1][0], pts[-1][1] + 4)] + bot[::-1]
    d.polygon(S(poly), fill=(214, 52, 52, 255))
    try:
        font = ImageFont.load_default(size=17 * SS)
    except TypeError:
        font = ImageFont.load_default()
    d.text(((px + 17) * SS, (top + 22) * SS), "18", font=font, fill=(255, 244, 228, 255), anchor="mm")
    # Cup and ball.
    ell(d, px, py + 1, 4.5, 1.6, (12, 14, 16, 255))
    ell(d, px - 42, py + 12, 3.6, 3.6, (250, 250, 246, 255))
    ell(d, px - 41, py + 15.5, 3.4, 1.0, (30, 44, 30, 160))

def ground(windows):
    lay = big_layer()
    d = ImageDraw.Draw(lay)
    tree_line(d)
    clubhouse(d, windows)
    # Rough rolling up to the trees.
    rough = [(X, HORIZON + 10 + 4 * math.sin(X / 90) + 2 * math.sin(X / 31)) for X in range(0, W + 1, 4)]
    d.polygon(S(rough + [(W, H), (0, H)]), fill=(34, 46, 44, 255))
    # Fairway: wide at the bottom centre, curving back to the green.
    gx, gy = GREEN
    left, right = [], []
    for i in range(41):
        t = i / 40                     # 0 at the green, 1 at the bottom edge
        y = gy + 8 + (H + 6 - gy - 8) * t
        cx = gx - 40 + (470 - (gx - 40)) * (t ** 1.4) - 60 * math.sin(t * math.pi)
        half = 90 + 230 * t ** 1.3
        left.append((cx - half, y))
        right.append((cx + half, y))
    d.polygon(S(left + right[::-1]), fill=(52, 76, 56, 255))
    # Mowing stripes across the fairway.
    for k in range(6):
        t0, t1 = 0.1 + k * 0.15, 0.1 + k * 0.15 + 0.07
        i0, i1 = int(t0 * 40), min(int(t1 * 40), 40)
        stripe = left[i0:i1 + 1] + right[i0:i1 + 1][::-1]
        d.polygon(S(stripe), fill=(58, 84, 60, 255))
    # The green: lighter, catching the sunset.
    ell(d, gx, gy, 138, 26, (44, 66, 50, 255))   # fringe
    ell(d, gx, gy, 124, 21, (78, 112, 70, 255))
    ell(d, gx + 24, gy - 5, 70, 10, (98, 126, 74, 255))  # sheen towards the sun
    # Bunker short and left of the green, lit warm sand with a shadowed lip.
    bx, by = gx - 158, gy + 26
    ell(d, bx, by - 2, 62, 15, (40, 54, 48, 255))
    ell(d, bx, by, 56, 12, (226, 180, 128, 255))
    ell(d, bx - 6, by + 4, 44, 6, (200, 152, 108, 255))
    # Flagstick shadow stretching towards the viewer.
    px, py = PIN
    d.polygon(S([(px - 1.2, py + 1), (px + 1.2, py + 1), (px - 22, py + 18), (px - 25, py + 18)]),
              fill=(52, 78, 52, 255))
    # Dark rough along the bottom for the logos and a frame to the scene.
    near = [(X, 404 + 3 * math.sin(X / 40) + 80 * max(0, (X - 300) / 170) ** 2) for X in range(0, 472, 4)]
    d.polygon(S(near + [(472, H), (0, H)]), fill=(16, 20, 26, 255))
    # A dark tree on the right edge to frame the hole.
    col = (16, 18, 28, 255)
    d.polygon(S([(772, HORIZON + 10), (784, HORIZON + 10), (788, H), (760, H)]), fill=col)
    for cx, cy, r in [(780, 230, 52), (746, 268, 40), (800, 290, 48), (760, 320, 34), (800, 190, 40)]:
        ell(d, cx, cy, r, r * 0.92, col)
    flag(lay)
    return lay

def glow_layer(windows):
    # Soft halos around the clubhouse windows, blurred at quarter size.
    q = 4
    halo = Image.new("RGB", (W // q, H // q), (0, 0, 0))
    hd = ImageDraw.Draw(halo)
    for x, y in windows:
        r = 9 / q
        hd.ellipse([x / q - r, y / q - r, x / q + r, y / q + r], fill=(200, 150, 80))
    halo = halo.filter(ImageFilter.GaussianBlur(3)).resize((W, H), Image.BILINEAR)
    return np.asarray(halo, np.float32)

def compose():
    img = stars(sky())
    pil = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).convert("RGBA")
    pil.alpha_composite(clouds())
    pil.alpha_composite(sun_disc().resize((W, H), Image.LANCZOS))
    windows = []
    fg = ground(windows).resize((W, H), Image.LANCZOS)
    pil.alpha_composite(fg)
    a = np.asarray(pil.convert("RGB"), np.float32) + glow_layer(windows) * 0.5
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))

def to_rgb565(img):
    # Ordered dithering hides banding in the sky gradient.
    a = np.asarray(img, np.float32)
    bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) / 16 - 0.5
    m = np.tile(bayer, (H // 4 + 1, W // 4 + 1))[:H, :W]
    r = np.clip(np.round(a[..., 0] / 255 * 31 + m), 0, 31).astype(np.uint16)
    g = np.clip(np.round(a[..., 1] / 255 * 63 + m), 0, 63).astype(np.uint16)
    b = np.clip(np.round(a[..., 2] / 255 * 31 + m), 0, 31).astype(np.uint16)
    return (r << 11) | (g << 5) | b

def write_c(px, path):
    data = px.astype("<u2").tobytes()
    lines = []
    for i in range(0, len(data), 24):
        lines.append("    " + ",".join("0x%02x" % v for v in data[i:i + 24]) + ",")
    path.write_text(
        "/* Generated by tools/gen_splash.py. Do not edit. */\n"
        "#include \"lvgl.h\"\n\n"
        "static const uint8_t splash_px[] = {\n" + "\n".join(lines) + "\n};\n\n"
        "const lv_image_dsc_t splash_img = {\n"
        "    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565,\n"
        "                .w = %d, .h = %d, .stride = %d },\n"
        "    .data_size = sizeof(splash_px),\n"
        "    .data = splash_px,\n"
        "};\n" % (W, H, W * 2))

if __name__ == "__main__":
    img = compose()
    root = Path(__file__).resolve().parent.parent
    write_c(to_rgb565(img), root / "components/ui/splash_img.c")
    if len(sys.argv) > 1:
        img.save(sys.argv[1])
