#!/usr/bin/env python3
"""Draws the welcome splash illustration and writes it as an LVGL image.

    python3 tools/gen_splash.py [preview.png]

Writes components/ui/splash_img.c (800x480 RGB565, about 750 KB of flash).
Needs Pillow and numpy. The firmware draws the text and the team logos on top of
this picture, so the wording can change without regenerating it.

The scene: dusk over two places. Left, Maryland hills with a lit ballpark; right,
the sun setting over Florida water behind palms. Dark sky at the top left keeps
the welcome text readable; the dark ground along the bottom holds the logos.
"""
import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

W, H = 800, 480
SS = 3                      # supersampling for smooth edges
HORIZON = 336               # y of the water line
SUN = (668, 336)
SHORE = 540                 # x where the Maryland hills give way to Florida water
BALLPARK = (330, 332)       # centre of the stadium's base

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
    # Night blue at the top to a dusk glow at the water line. Top colour is the UI's
    # background so the picture blends with the other screens.
    stops = [(0.00, (11, 15, 24)), (0.42, (20, 30, 62)), (0.68, (70, 58, 110)),
             (0.84, (176, 92, 104)), (0.94, (240, 146, 92)), (1.00, (255, 196, 128))]
    col = gradient(stops, HORIZON + 1)
    img = np.zeros((H, W, 3), np.float32)
    img[:HORIZON + 1] = col[:, None, :]
    img[HORIZON + 1:] = col[-1]
    # Warm glow around the setting sun, wider than tall.
    yy, xx = np.mgrid[0:H, 0:W]
    d = np.hypot((xx - SUN[0]) / 1.9, yy - SUN[1])
    glow = (np.exp(-(d / 130.0) ** 2) * 0.6)[..., None]
    img = img * (1 - glow) + np.array([255, 200, 130], np.float32) * glow
    return img

def water(img):
    # Florida side: water from the horizon down, darker with distance from the sun,
    # with a broken reflection streak under it.
    y0 = HORIZON + 1
    rows = H - y0
    top, bot = np.array([150, 92, 108], np.float32), np.array([26, 26, 52], np.float32)
    t = (np.arange(rows, dtype=np.float32) / rows) ** 0.6
    base = top * (1 - t[:, None]) + bot * t[:, None]
    img[y0:, :] = base[:, None, :]
    rnd = random.Random(7)
    streak = Image.new("L", (W, H), 0)
    sd = ImageDraw.Draw(streak)
    y = y0 + 2
    while y < H:
        k = (y - y0) / rows
        half = 26 + 70 * k
        for _ in range(3):
            x = SUN[0] + rnd.uniform(-half, half)
            ln = rnd.uniform(8, 30) * (1 + 2 * k)
            sd.line([(x - ln / 2, y), (x + ln / 2, y)], fill=int(230 * (1 - 0.75 * k)), width=2)
        y += 3 + int(5 * k)
    a = np.asarray(streak.filter(ImageFilter.GaussianBlur(0.8)), np.float32)[..., None] / 255
    img[:] = img * (1 - a) + np.array([255, 214, 150], np.float32) * a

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

def ridge(seed, base, amp, freqs, x0=0, x1=W, fall=None, stop_y=HORIZON + 4):
    """Hill line from x0 to x1; fall: (x, depth) where it slopes down to the water,
    ending once it is below stop_y."""
    rnd = random.Random(seed)
    phases = [rnd.random() * 6.28 for _ in freqs]
    pts = []
    for X in np.arange(x0, x1 + 1, 1.0):
        y = base
        for (f, a), p in zip(freqs, phases):
            y -= amp * a * math.sin(X / W * f * 6.283 + p)
        if fall and X > fall[0]:
            u = min((X - fall[0]) / (x1 - fall[0]), 1)
            y += fall[1] * (u * u * (3 - 2 * u))
        pts.append((X, y))
        if fall and X > fall[0] and y > stop_y:
            break
    return pts

def clouds():
    # A few long dusk clouds lit from below, right of the text.
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    rnd = random.Random(11)
    for cx, cy, w, col in [(690, 120, 170, (122, 82, 120)), (530, 258, 170, (196, 108, 106)),
                           (720, 276, 130, (226, 132, 104))]:
        for _ in range(9):
            x = cx + rnd.uniform(-w / 2, w / 2)
            y = cy + rnd.uniform(-4, 4)
            rw, rh = rnd.uniform(w * 0.18, w * 0.34), rnd.uniform(5, 10)
            d.ellipse([x - rw, y - rh, x + rw, y + rh], fill=col + (200,))
        # Bright underside.
        d.ellipse([cx - w * 0.42, cy + 3, cx + w * 0.42, cy + 9], fill=tuple(int(v) for v in lerp(col, (255, 196, 140), 0.5)) + (150,))
    return lay.filter(ImageFilter.GaussianBlur(2.2))

def palm(d, x, base_y, h, lean, col):
    """Palm silhouette: curved trunk, drooping fronds. Coordinates in screen px."""
    top = (x + lean, base_y - h)
    trunk = []
    for i in range(21):
        t = i / 20
        trunk.append((x + lean * t * t, base_y - h * t))
    for i in range(20):
        (ax, ay), (bx, by) = trunk[i], trunk[i + 1]
        w = (5.5 - 2.5 * i / 20) * h / 120
        d.line(S([(ax, ay), (bx, by)]), fill=col, width=int(w * SS))
    for ang, ln, droop in [(-170, 1.0, 0.55), (-140, 0.9, 0.45), (-105, 0.6, 0.2), (-70, 0.65, 0.25),
                           (-35, 0.95, 0.5), (-5, 1.0, 0.6), (-200, 0.8, 0.6), (25, 0.75, 0.65)]:
        L = h * 0.48 * ln
        a = math.radians(ang)
        pts = []
        for i in range(13):
            t = i / 12
            px = top[0] + math.cos(a) * L * t
            py = top[1] + math.sin(a) * L * t + droop * L * t * t
            pts.append((px, py))
        # Frond as a tapered polygon.
        left, right = [], []
        for i, (px, py) in enumerate(pts):
            t = i / 12
            wdt = (1 - t) * h * 0.05 + 0.6
            nx, ny = -math.sin(a), math.cos(a)
            left.append((px + nx * wdt, py + ny * wdt))
            right.append((px - nx * wdt, py - ny * wdt))
        d.polygon(S(left + right[::-1]), fill=col)
    r = h * 0.035
    d.ellipse(S([(top[0] - r, top[1] - r), (top[0] + r, top[1] + r)]), fill=col)

def ballpark(d, glow_pts):
    """Stadium bowl on the Maryland hills, lit for a night game."""
    cx, by = BALLPARK
    col = (24, 22, 42, 255)
    # Bowl: low wide trapezoid with a curved top edge.
    top = [(cx - 96 + 192 * t, by - 26 - 7 * math.sin(math.pi * t)) for t in np.linspace(0, 1, 40)]
    d.polygon(S([(cx - 108, by + 20)] + top + [(cx + 108, by + 20)]), fill=col)
    # Lit rim of the upper deck.
    d.line(S(top), fill=(255, 230, 180, 255), width=int(1.6 * SS))
    # Light towers with banks of lamps.
    for tx, th in [(cx - 84, 62), (cx + 84, 62), (cx - 30, 46), (cx + 30, 46)]:
        top_y = by - 26 - th
        d.line(S([(tx, by - 30), (tx, top_y + 6)]), fill=col, width=int(3 * SS))
        bw = 16 if th > 50 else 13
        d.rectangle(S([(tx - bw / 2, top_y - 6), (tx + bw / 2, top_y + 6)]), fill=col)
        for i in range(4):
            for j in range(2):
                lx = tx - bw / 2 + 3 + i * (bw - 6) / 3
                ly = top_y - 3 + j * 6
                d.ellipse(S([(lx - 1.6, ly - 1.6), (lx + 1.6, ly + 1.6)]), fill=(255, 250, 230, 255))
        glow_pts.append((tx, top_y, 1.0 if th > 50 else 0.75))

def foreground(glow_pts):
    lay = big_layer()
    d = ImageDraw.Draw(lay)
    # Far Maryland ridge, then the ballpark hill, then near hills; each one darker.
    far = ridge(3, HORIZON - 22, 10, [(2.0, 0.6), (5.0, 0.3), (11, 0.15)], 0, SHORE + 80, (SHORE - 90, 60))
    d.polygon(S(far + [(far[-1][0], HORIZON + 6), (0, HORIZON + 6)]), fill=(76, 56, 98, 255))
    # Tree line along the far ridge.
    rnd = random.Random(5)
    for X, Y in far[::7]:
        if X > SHORE - 70:
            break
        r = rnd.uniform(4, 8)
        d.ellipse(S([(X - r, Y - r * 1.3), (X + r, Y + r)]), fill=(76, 56, 98, 255))
    ballpark(d, glow_pts)
    mid = ridge(8, HORIZON + 8, 8, [(1.4, 0.7), (4.0, 0.3)], 0, SHORE + 160, (SHORE - 90, 90), stop_y=416)
    d.polygon(S(mid + [(mid[-1][0], H), (0, H)]), fill=(36, 30, 58, 255))
    # Near ground across the whole width, close to the UI background colour, for the logos.
    near = ridge(13, 408, 9, [(1.0, 0.8), (3.0, 0.25)])
    d.polygon(S(near + [(W, H), (0, H)]), fill=(14, 16, 26, 255))
    # Palms on the Florida shore: a spit of land on the right.
    # Low Florida shore rising gently from the water on the right.
    shore = [(X, HORIZON + 50 - 26 * (1 - math.exp(-(X - 560) / 60)) - 3 * math.sin(X / 23))
             for X in np.arange(560, W + 1, 2.0)]
    d.polygon(S(shore + [(W, H), (560, H)]), fill=(22, 20, 40, 255))
    pc = (16, 14, 30, 255)
    palm(d, 742, HORIZON + 34, 150, 18, pc)
    palm(d, 775, HORIZON + 36, 118, -14, pc)
    palm(d, 618, HORIZON + 44, 92, 12, pc)
    return lay

def glow_layer(glow_pts):
    # Soft halos around the stadium lights and the sun, blurred at quarter size.
    q = 4
    halo = Image.new("RGB", (W // q, H // q), (0, 0, 0))
    hd = ImageDraw.Draw(halo)
    for x, y, k in glow_pts:
        r = 16 * k / q
        c = int(255 * k)
        hd.ellipse([x / q - r, y / q - r, x / q + r, y / q + r], fill=(c, int(c * 0.92), int(c * 0.75)))
    # Broad light over the field.
    bx, by = BALLPARK
    hd.ellipse([(bx - 100) / q, (by - 60) / q, (bx + 100) / q, (by - 20) / q], fill=(150, 140, 110))
    halo = halo.filter(ImageFilter.GaussianBlur(5)).resize((W, H), Image.BILINEAR)
    return np.asarray(halo, np.float32)

def sun_disc():
    lay = big_layer()
    d = ImageDraw.Draw(lay)
    r = 30
    x, y = SUN
    d.ellipse(S([(x - r, y - r), (x + r, y + r)]), fill=(255, 236, 196, 255))
    # Cut at the water line: only the top half shows.
    d.rectangle(S([(x - r - 2, HORIZON + 1), (x + r + 2, y + r + 2)]), fill=(0, 0, 0, 0))
    return lay

def compose():
    img = sky()
    water(img)
    img = stars(img)
    pil = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).convert("RGBA")
    pil.alpha_composite(clouds())
    pil.alpha_composite(sun_disc().resize((W, H), Image.LANCZOS))
    glow_pts = []
    fg = foreground(glow_pts).resize((W, H), Image.LANCZOS)
    a = np.asarray(pil.convert("RGB"), np.float32) + glow_layer(glow_pts) * 0.6
    pil = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert("RGBA")
    pil.alpha_composite(fg)
    return pil.convert("RGB")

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
