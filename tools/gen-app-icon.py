#!/usr/bin/env python3
"""Render the application icons and the macOS disk image background into packaging/ (ADR 0030).

The icon is the website favicon (Hub-Tansky/rv2-website, website/img/favicon.svg) grown up: a dark rounded tile, a blue ball bottom-left
and a red ball top-right, shooting at each other (muzzle flashes and two side-by-side tracers). Large sizes add
sphere shading and a light edge that keeps the tile visible on dark docks and taskbars; 16, 24 and 32 px drop the
shading and the tracers so they stay sharp.

Writes, relative to the repository root:
  packaging/icons/roboviolence2.icns          macOS: Apple's grid (824 px squircle in 1024) with its drop shadow
  packaging/icons/roboviolence2.ico           Windows: 16-256 px, near full bleed, no baked shadow
  packaging/icons/hicolor/<n>x<n>/apps/com.roboviolence.RoboViolence2.png
                                              Linux hicolor tree (installed as is); 128 px is the client's
                                              window icon (same art as the .ico)
  packaging/icons/store/*.png                 Microsoft Store package logos (packaging/make_msix.py, ADR ROBO-496)
  packaging/macos/dmg-background(@2x).png     the .dmg window: arrow from the app to Applications, laid out by
                                              packaging/macos/dmg-layout.json (make-package.py reads it too)

The outputs are committed: run this only to change the art. Needs numpy and Pillow (not a build dependency).
Usage: tools/gen-app-icon.py [--font <ttf/otf for the .dmg caption, default Inter Regular as on Debian/Ubuntu>] | --store-only
"""
import argparse
from collections import namedtuple
import io
import json
import os
import struct

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICONS = os.path.join(ROOT, "packaging", "icons")
MACOS = os.path.join(ROOT, "packaging", "macos")
SS = 4  # supersampling per output pixel of the .dmg background
ICON_SS = 3  # supersampling per output pixel of the icon

MAC_SIZES = (1024, 512, 256, 128, 64, 32, 16)
# The full set iconutil writes: each type holds a PNG of this many pixels (the 2x types reuse the same images)
ICNS_TYPES = (("icp4", 16), ("icp5", 32), ("ic11", 32), ("ic12", 64), ("ic07", 128), ("ic13", 256),
              ("ic08", 256), ("ic14", 512), ("ic09", 512), ("ic10", 1024))
PNG_SIZES = (16, 24, 32, 48, 64, 128, 256, 512)
ICO_SIZES = (256, 128, 64, 48, 32, 24, 16)
FLAT_MAX = 32  # sizes up to this are drawn flat: no shading, no tracers

# The .dmg window, in points. The image is as tall as the whole window, so whether Finder counts the title bar in
# the window bounds or not, no edge of it shows.
with open(os.path.join(MACOS, "dmg-layout.json")) as f:
    DMG = json.load(f)


def hexrgb(h):
    h = h.lstrip("#")
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float) / 255


BG_TOP, BG_BOT, BG_FLAT = hexrgb("#2a2f40"), hexrgb("#12141b"), hexrgb("#1b1e28")
BLUE, RED, EDGE = hexrgb("#2f7df6"), hexrgb("#e5383b"), hexrgb("#4a5170")
FLASH = hexrgb("#ffd166")
# In favicon units (0..32): ball radius and balls (centre, colour, shot colour; smaller and further apart than in
# favicon.svg to make room for the shots), how far round the rim each gun sits from the line to the other ball (so
# the two tracers run side by side), tracer length and muzzle flash radius
Ball = namedtuple("Ball", "x y colour shot")
BALL_R = 5.2
BALLS = (Ball(9.5, 22.5, BLUE, hexrgb("#8fd8ff")), Ball(22.5, 9.5, RED, hexrgb("#ff9a3c")))
GUN_ANGLE = np.radians(40)
TRACER_LEN = 5.0
FLASH_R = 2.4


def shots():
    """(muzzle x, y, unit direction x, y, shot colour) for each ball firing at the other."""
    out = []
    for ball, target in zip(BALLS, BALLS[::-1]):
        dx, dy = target.x - ball.x, target.y - ball.y
        n = np.hypot(dx, dy)
        dx, dy = dx / n, dy / n
        ca, sa = np.cos(GUN_ANGLE), np.sin(GUN_ANGLE)
        gx, gy = dx * ca - dy * sa, dx * sa + dy * ca
        out.append((ball.x + gx * BALL_R, ball.y + gy * BALL_R, dx, dy, ball.shot))
    return out


SHOTS = shots()


def superellipse_mask(X, Y, cx, cy, half, n=5.0):
    # Apple-like squircle |x|^n + |y|^n <= 1, antialiased by the supersampling
    return ((np.abs((X - cx) / half) ** n + np.abs((Y - cy) / half) ** n) <= 1.0).astype(float)


def rrect_mask(X, Y, x0, y0, size, r):
    dx = np.maximum(np.maximum(x0 + r - X, X - (x0 + size - r)), 0)
    dy = np.maximum(np.maximum(y0 + r - Y, Y - (y0 + size - r)), 0)
    inside = (X >= x0) & (X <= x0 + size) & (Y >= y0) & (Y <= y0 + size)
    return (inside & (dx * dx + dy * dy <= r * r)).astype(float)


def over(dst, rgb, a):
    a = a[..., None]
    dst[..., :3] = rgb * a + dst[..., :3] * (1 - a)
    dst[..., 3:] = a + dst[..., 3:] * (1 - a)


def render(px, style):
    """style: 'mac' (824/1024 squircle + shadow), 'full' (Windows/Linux, small margin), 'flat' (favicon)."""
    N = px * ICON_SS
    Y, X = np.mgrid[0:N, 0:N].astype(float) + 0.5
    X /= N
    Y /= N
    img = np.zeros((N, N, 4))
    if style == "mac":
        x0, size = 100 / 1024, 824 / 1024
        tile = superellipse_mask(X, Y, 0.5, 0.5, size / 2)
        inner = superellipse_mask(X, Y, 0.5, 0.5, size / 2 - size * 0.4 / 32)
    elif style == "full":
        x0, size = 32 / 1024, 960 / 1024
        tile = rrect_mask(X, Y, x0, x0, size, size * 0.1875)
        w = size * 0.4 / 32
        inner = rrect_mask(X, Y, x0 + w, x0 + w, size - 2 * w, size * 0.1875 - w)
    else:  # the favicon: full bleed, 6/32 corners
        x0, size = 0.0, 1.0
        tile = rrect_mask(X, Y, 0, 0, 1, 6 / 32)
        inner = rrect_mask(X, Y, 1 / 32, 1 / 32, 30 / 32, 5 / 32)

    # U, V: favicon units (0..32) across the tile
    U = (X - x0) / size * 32
    V = (Y - x0) / size * 32
    if style == "flat":
        over(img, BG_FLAT, tile)
    else:
        t = np.clip(V / 32, 0, 1)[..., None]
        img[..., :3] = BG_TOP * (1 - t) + BG_BOT * t
        img[..., 3] = tile
        img[..., :3] += (tile * np.clip(1 - V / 1.2, 0, 1) * 0.10)[..., None]  # faint top rim light

    # edge stroke so the dark tile stays visible on dark docks and taskbars
    ea = (np.clip(tile - inner, 0, 1) * (1.0 if style == "flat" else 0.6))[..., None]
    img[..., :3] = EDGE * ea + img[..., :3] * (1 - ea)

    if style != "flat":  # at 16-32 px the tracers turn the picture into a dumbbell; the flashes alone carry it
        for (mx, my, dx, dy, shot) in SHOTS:
            # tracer: tapered streak from the muzzle toward the other ball, brightest at the head
            tU, tV = U - mx, V - my
            along = tU * dx + tV * dy
            perp = np.abs(-tU * dy + tV * dx)
            k = np.clip(along / TRACER_LEN, 0, 1)
            width = 0.25 + 0.55 * k
            inside = (along >= 0) & (along <= TRACER_LEN)
            core = np.clip(1 - perp / width, 0, 1) * inside * (0.35 + 0.65 * k)
            glow = np.exp(-(perp / (width * 2.6)) ** 2) * inside * (0.2 + 0.5 * k) * 0.55
            over(img, shot, glow * tile)
            over(img, np.minimum(shot * 0.5 + 0.6, 1), core * tile)

    for cx, cy, base, _ in BALLS:
        d = np.hypot(U - cx, V - cy)
        ball = (d <= BALL_R).astype(float) * tile
        if style == "flat":
            over(img, base, ball)
            continue
        # contact shadow below and right of the ball
        sd = np.hypot(U - cx - 0.6, V - cy - 1.1)
        sh = np.clip(1 - (sd - (BALL_R - 0.8)) / 1.6, 0, 1) * 0.45 * tile * (1 - ball)
        img[..., :3] *= (1 - sh)[..., None]
        # sphere shading, light from the upper left
        ld = np.clip(np.hypot(U - (cx - 0.4 * BALL_R), V - (cy - 0.43 * BALL_R)) / (1.5 * BALL_R), 0, 1)[..., None]
        col = np.minimum(base * 1.35 + 0.08, 1) * (1 - ld) + base * ld
        rimk = np.clip((d - (BALL_R - 1.4)) / 1.4, 0, 1)[..., None]
        col = col * (1 - rimk * 0.55) + base * 0.45 * rimk * 0.55
        sx, sy = cx - 0.38 * BALL_R, cy - 0.42 * BALL_R  # specular highlight
        sp = np.exp(-(((U - sx) / 1.4) ** 2 + ((V - sy) / 0.95) ** 2))[..., None] * 0.55
        col = col * (1 - sp) + sp
        a = ball[..., None]
        img[..., :3] = col * a + img[..., :3] * (1 - a)

    for (mx, my, dx, dy, shot) in SHOTS:
        # muzzle flash: 5-point star aimed along the shot, hot white core
        fU, fV = U - mx, V - my
        r = np.hypot(fU, fV)
        th = np.arctan2(fV, fU) - np.arctan2(dy, dx)
        spikes = 0.5 + 0.5 * np.cos(5 * th)
        fwd = np.clip(np.cos(th), 0, 1)
        reach = FLASH_R * (0.45 + 0.55 * spikes ** 3) * (0.7 + 0.5 * fwd)
        star = np.clip((reach - r) / 0.35, 0, 1)
        if style == "flat":
            over(img, FLASH, star * tile)
            continue
        over(img, shot, np.exp(-(r / (FLASH_R * 1.1)) ** 2) * 0.6 * tile)  # halo
        over(img, FLASH, star * tile)
        over(img, np.ones(3), np.clip((FLASH_R * 0.42 - r) / 0.3, 0, 1) * tile)

    img[..., :3] = np.clip(img[..., :3], 0, 1) * img[..., 3:]  # premultiplied, for a clean downscale
    im = Image.fromarray((img * 255).round().astype(np.uint8), "RGBa").resize((px, px), Image.LANCZOS)
    im = im.convert("RGBA")

    if style == "mac":
        # Apple's icon shadow: black ~30 %, ~12/1024 down, ~28/1024 blur
        a = Image.fromarray(np.array(im)[..., 3], "L")
        canvas = Image.new("L", (px, px), 0)
        canvas.paste(a, (0, max(1, round(px * 12 / 1024))))
        canvas = canvas.filter(ImageFilter.GaussianBlur(px * 28 / 1024 / 2))
        shadow = Image.new("RGBA", (px, px), (0, 0, 0, 0))
        shadow.putalpha(canvas.point(lambda v: int(v * 0.30)))
        im = Image.alpha_composite(shadow, im)
    return im


def write_icns(path, images):
    def png(im):
        buf = io.BytesIO()
        im.save(buf, "PNG", optimize=True)
        return buf.getvalue()

    body = b"".join(t.encode() + struct.pack(">I", 8 + len(d)) + d
                    for t, d in ((t, png(images[n])) for t, n in ICNS_TYPES))
    with open(path, "wb") as f:
        f.write(b"icns" + struct.pack(">I", 8 + len(body)) + body)


def dmg_background(scale, font_path):
    """Light window (Finder's own look), a grey arrow between the two icon slots, a one-line caption."""
    w, h = DMG["window"][0] * scale, DMG["window"][1] * scale
    t = np.linspace(0, 1, h)[:, None, None]
    top, bot = np.array([250, 250, 252], float), np.array([236, 237, 241], float)
    im = Image.fromarray(np.broadcast_to(top * (1 - t) + bot * t, (h, w, 3)).round().astype(np.uint8), "RGB")
    s = SS * scale
    big = im.resize((w * SS, h * SS), Image.NEAREST)
    draw = ImageDraw.Draw(big)
    grey = (142, 146, 156)
    y = DMG["app"][1] * s
    x0, x1 = (DMG["app"][0] + 96) * s, (DMG["applications"][0] - 96) * s
    width, head = 6 * s, 22 * s
    draw.line([(x0, y), (x1 - width // 2, y)], fill=grey, width=width)
    draw.line([(x1 - head, y - head), (x1, y), (x1 - head, y + head)], fill=grey, width=width, joint="curve")
    for (cx, cy) in ((x0, y), (x1 - head, y - head), (x1 - head, y + head), (x1, y)):
        r = width // 2
        draw.ellipse([cx - r, cy - r, cx + r, cy + r], fill=grey)
    im = big.resize((w, h), Image.LANCZOS)
    font = ImageFont.truetype(font_path, 14 * scale)
    ImageDraw.Draw(im).text((w // 2, DMG["caption_y"] * scale), "Drag Robo Violence 2 to Applications", font=font,
                            fill=(110, 115, 128), anchor="mm")
    return im


def write_store_logos(folder):
    """Each logo at 100 % and 200 % scale; the Start tile's icon fills two thirds of its tile"""
    os.makedirs(folder, exist_ok=True)
    for name, size, icon in (("StoreLogo", 50, 50), ("Square44x44Logo", 44, 44), ("Square150x150Logo", 150, 100)):
        for scale, suffix in ((1, ""), (2, ".scale-200")):
            im = Image.new("RGBA", (size * scale, size * scale), (0, 0, 0, 0))
            margin = (size - icon) * scale // 2
            im.paste(render(icon * scale, "full"), (margin, margin))
            im.save(os.path.join(folder, f"{name}{suffix}.png"), optimize=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--font", default="/usr/share/fonts/opentype/inter/Inter-Regular.otf")
    parser.add_argument("--store-only", action="store_true", help="write only packaging/icons/store/ (needs no font)")
    args = parser.parse_args()
    write_store_logos(os.path.join(ICONS, "store"))
    if args.store_only:
        return
    if not os.path.isfile(args.font):
        parser.error(f"no font at {args.font}: pass --font (the committed caption uses Inter Regular)")
    font = args.font
    os.makedirs(ICONS, exist_ok=True)

    mac = {s: render(s, "mac") for s in MAC_SIZES}
    write_icns(os.path.join(ICONS, "roboviolence2.icns"), mac)

    icons = {s: render(s, "flat" if s <= FLAT_MAX else "full") for s in PNG_SIZES}
    for s in PNG_SIZES:
        apps = os.path.join(ICONS, "hicolor", f"{s}x{s}", "apps")
        os.makedirs(apps, exist_ok=True)
        icons[s].save(os.path.join(apps, "com.roboviolence.RoboViolence2.png"), optimize=True)
    icons[256].save(os.path.join(ICONS, "roboviolence2.ico"), sizes=[(s, s) for s in ICO_SIZES],
                    append_images=[icons[s] for s in ICO_SIZES[1:]])

    dmg_background(1, font).save(os.path.join(MACOS, "dmg-background.png"), optimize=True)
    dmg_background(2, font).save(os.path.join(MACOS, "dmg-background@2x.png"), optimize=True)


if __name__ == "__main__":
    main()
