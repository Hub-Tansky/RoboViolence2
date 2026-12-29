#!/usr/bin/env python3
"""Fixture art pack (ROBO-264): stands in for the real art pack (ROBO-260), which is never in this repository.

Usage: art_pack_fixture.py <base manifest> <out dir>
Writes <out dir>/main/pack.tsv and one flat-colour PNG per texture id of the base pack, the size of the base texture and
with alpha where it is 32-bit, under licence LicenseRef-RV2-Art. That includes the map pieces of the four look folders
(textures/themes/<look>/floor_plate_0 ..., ROBO-259, ROBO-293, ROBO-302), which the base pack lists without files, so on the fixture
the client draws floor and walls from pieces in every look (tests/autotest/art-pack-looks.txt). It also
writes a flat-colour textures/splash, unused under --placeholders. Stacked over the base pack (BV2_DATA_DIR, ADR 0069), it
makes the game draw PNGs from a pack with its own manifest, as the art will. It has no font: the real pack carries
fonts/babo as a TTF (Teko, ROBO-271), and text_fit tests that bake.
It also holds one full-colour skin with its team mask, skins/skin10 (ROBO-258): grey above, dark below, a red equator
band the mask covers and a red stripe above it that the mask leaves out, so a frame shows team colour lands on the mask only.
And one ball shell, models/shells/auger-free (ROBO-465), a plain green ball the Appearance page draws on its first card.
And the interface glyph textures/ui/dot, a white square, so a frame shows where it is drawn and in which tint (ROBO-337).
Then it runs tools/check-pack.py --base on it; exit 0 when the pack passes.
"""
import os
import math
import re
import runpy
import shutil
import struct
import subprocess
import sys
import wave
import zlib


def png_rows(path, width, rows, colour_type):
    """An 8-bit PNG from rows of pixel bytes, top row first; colour type 0 grey, 2 RGB, 6 RGBA"""
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    pixels = zlib.compress(b"".join(b"\0" + row for row in rows), 9)
    header = struct.pack(">IIBBBBB", width, len(rows), 8, colour_type, 0, 0, 0)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", pixels) + chunk(b"IEND", b""))


def png(path, width, height, rgba, alpha):
    """A flat-colour 8-bit PNG, RGBA when alpha else RGB"""
    pixel = bytes(rgba if alpha else rgba[:3])
    png_rows(path, width, [pixel * width] * height, 6 if alpha else 2)


SKIN_W, SKIN_H = 512, 256
PAINT_RED = bytes([232, 52, 58])  # the red the art paints team parts in (game/src/Skins.h PAINT_RED)


def skin_row(y):
    """Kind of row y of the fixture skin: band (masked red), stripe (red, not masked), top or bottom"""
    if SKIN_H * 7 // 16 <= y < SKIN_H * 9 // 16:
        return "band"
    if SKIN_H * 5 // 16 <= y < SKIN_H * 6 // 16:
        return "stripe"
    return "top" if y < SKIN_H // 2 else "bottom"


def full_colour_skin(out, name):
    """skins/<name> and skins/<name>_mask (ROBO-258); rows only, so the ball looks the same however it spins"""
    fill = {"band": PAINT_RED, "stripe": PAINT_RED, "top": bytes([170, 170, 180]), "bottom": bytes([60, 60, 70])}
    png_rows(os.path.join(out, "main", "skins", name + ".png"), SKIN_W,
             [fill[skin_row(y)] * SKIN_W for y in range(SKIN_H)], 2)
    png_rows(os.path.join(out, "main", "skins", name + "_mask.png"), SKIN_W,
             [bytes([255 if skin_row(y) == "band" else 0]) * SKIN_W for y in range(SKIN_H)], 0)
    return [(f"skins/{name}", f"skins/{name}.png", f"PNG {SKIN_W}×{SKIN_H}×24"),
            (f"skins/{name}_mask", f"skins/{name}_mask.png", f"PNG {SKIN_W}×{SKIN_H}×8")]


def shell(path, rgb):
    """A ball shell (ROBO-465): a sphere of radius 50 DKO units in one colour; returns its manifest format"""
    def point(i, j):
        a, b = math.tau * i / 16, math.pi * j / 8 - math.pi / 2
        return [math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b)]
    normals = [p for i in range(16) for j in range(8)
               for p in (point(i, j), point(i + 1, j), point(i + 1, j + 1), point(i, j), point(i + 1, j + 1), point(i, j + 1))]
    group = {"material": 0, "uvs": [[0, 0]] * len(normals), "normals": [normals],
             "vertices": [[[50 * c for c in n] for n in normals]]}
    material = {"name": "Shell", "diffuse": [*rgb, 1], "texture": None, "two_sided": False}
    tool = runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "gltf-to-dko.py"))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(tool["write_dko"]([material], [{"name": "Shell", "groups": [group]}], []))
    return f"DKO v2, {len(normals) // 3} triangles, 1 frame"


CLEAR_TEXTURES = {"textures/effects/exhaust_smoke_atlas", "textures/effects/spray_paint", "textures/effects/spray_marks"}


def colour(texture_id):
    """A stable, saturated colour per id, so a frame shows which textures came from the fixture"""
    h = zlib.crc32(texture_id.encode())
    return [64 + (h & 0xBF), 64 + ((h >> 8) & 0xBF), 64 + ((h >> 16) & 0xBF), 255]


def make(base, out):
    rows = ["# Fixture art pack (tests/art_pack_fixture.py, ROBO-264): flat colours, no real art",
            "id\tfile\ttype\tformat\tauthor\ttool\tlicence\tsource"]
    for line in open(base, encoding="utf-8"):
        cols = line.rstrip("\n").split("\t")
        size = re.match(r"PNG (\d+)×(\d+)×(24|32)$", cols[3]) if len(cols) >= 4 and cols[2] == "texture" else None
        if line.startswith("#") or not size:
            continue
        file = os.path.splitext(cols[1])[0] + ".png"
        # the exhaust smoke loop (ROBO-311) is drawn without alpha test: a flat opaque fill would paint squares over the
        # pipes, so the fixture's atlas is clear
        rgba = [0, 0, 0, 0] if cols[0] in CLEAR_TEXTURES else colour(cols[0])
        png(os.path.join(out, "main", file), int(size[1]), int(size[2]), rgba, size[3] == "32")
        rows.append("\t".join([cols[0], file, "texture", f"PNG {size[1]}×{size[2]}×{size[3]}", "RV2 tests",
                               "tests/art_pack_fixture.py", "LicenseRef-RV2-Art", "generated fixture"]))
    for skin_id, file, size in full_colour_skin(out, "skin10"):
        rows.append("\t".join([skin_id, file, "texture", size, "RV2 tests", "tests/art_pack_fixture.py", "LicenseRef-RV2-Art",
                               "generated fixture"]))
    size = shell(os.path.join(out, "main", "models", "shells", "auger-free.DKO"), [.1, .8, .2])
    rows.append("\t".join(["models/shells/auger-free", "models/shells/auger-free.DKO", "model", size, "RV2 tests",
                           "tests/art_pack_fixture.py", "LicenseRef-RV2-Art", "generated fixture"]))
    png(os.path.join(out, "main", "textures", "ui", "dot.png"), 32, 32, [255, 255, 255, 255], True)
    rows.append("\t".join(["textures/ui/dot", "textures/ui/dot.png", "texture", "PNG 32×32×32", "RV2 tests",
                           "tests/art_pack_fixture.py", "LicenseRef-RV2-Art", "generated fixture"]))
    with open(os.path.join(out, "main", "pack.tsv"), "w", encoding="utf-8") as f:
        f.write("\n".join(rows) + "\n")
    return len(rows) - 2


def make_theme(out):
    """A theme pack (ROBO-280): a red skins/skin10 without its mask, a red ball shell, a white HUD flag icon and a silent sounds/Music"""
    main = os.path.join(out, "main")
    png(os.path.join(main, "skin10.png"), SKIN_W, SKIN_H, PAINT_RED, False)
    shell(os.path.join(main, "shell.DKO"), [.9, .1, .1])
    png(os.path.join(main, "flag.png"), 64, 64, [255, 255, 255, 255], True)
    with wave.open(os.path.join(main, "music.wav"), "wb") as f:
        f.setparams((1, 2, 44100, 0, "NONE", ""))
        f.writeframes(bytes(88200))
    rows = [("id", "file", "type", "format", "author", "tool", "licence", "source")]
    rows += [(i, file, kind, "", "RV2 tests", "", "GPL-3.0-or-later", "generated fixture") for i, file, kind in (
        ("skins/skin10", "skin10.png", "texture"), ("textures/BlueFlag", "flag.png", "texture"),
        ("sounds/Music", "music.wav", "sound"), ("models/shells/auger-free", "shell.DKO", "model"))]
    with open(os.path.join(main, "pack.tsv"), "w", encoding="utf-8") as f:
        f.write("".join("\t".join(row) + "\n" for row in rows))
    return out


def theme_pref_files(base, scratch):
    """Pref dir files (run_client) with the fixture art pack installed in assets/ and the theme pack as packs/theme"""
    shutil.rmtree(scratch, ignore_errors=True)
    make(base, os.path.join(scratch, "assets"))
    make_theme(os.path.join(scratch, "packs", "theme"))
    source = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "game", "src", "ArtPack.cpp")
    pin = re.search(r'RV2_ART_PACK_VERSION "(.+)"', open(source, encoding="utf-8").read())[1]
    files = {"assets/VERSION": pin.encode() + b"\n"}
    for folder, _, names in os.walk(scratch):
        for name in names:
            path = os.path.join(folder, name)
            files[os.path.relpath(path, scratch)] = open(path, "rb").read()
    return files


# Lines the client prints when an asset fails to load (engine/zeven/src/dkt.cpp, dks.cpp, dkf.cpp, game/src/AssetRegistry.cpp)
MISSING = re.compile(r"^(Cannot open texutre file: |dks: cannot load |dkf: cannot load |asset: unknown id ).*$", re.M)


def pack_dir(base, out):
    """The art pack an art-pack test stacks over the base pack: the unpacked real pack RV2_TEST_ART_PACK names
    (tests/real_art_pack.py, ROBO-315) when it is set, else the fixture, made in out"""
    real = os.environ.get("RV2_TEST_ART_PACK")
    if real:
        return os.path.abspath(real)
    shutil.rmtree(out, ignore_errors=True)
    make(base, out)
    return out


def missing_assets(output):
    """The asset load failures in a client's output, checked only on the real pack (the fixture leaves ids to the base
    pack on purpose); [] elsewhere"""
    if not os.environ.get("RV2_TEST_ART_PACK"):
        return []
    return [m.group(0) for m in MISSING.finditer(output)]


def main():
    base, out = sys.argv[1], sys.argv[2]
    count = make(base, out)
    check = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "check-pack.py")
    r = subprocess.run([sys.executable, check, os.path.join(out, "main"), "--base", base])
    print(f"{'ok' if r.returncode == 0 else 'FAIL'}: fixture art pack with {count} textures in {out}")
    return r.returncode


if __name__ == "__main__":
    sys.exit(main())
