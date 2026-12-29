#!/usr/bin/env python3
"""Screenshot regression (Phase T7): run the autotest script tests/golden/<name>.txt, which takes `screenshot <name>`,
with the config lines in tests/golden/<name>.cfg if there is one, and compare the frame with tests/golden/<name>.png
within a tolerance. A name starting with `art-pack-` runs on the fixture art pack stacked over the base pack
(tests/art_pack_fixture.py, ROBO-264); with RV2_TEST_ART_PACK set it runs on that real pack instead (ROBO-315), keeps
the frame as <scratch>/<name>-real.png and fails only when an asset did not load, never on the golden. `theme-pack` runs
with a theme pack chosen by --pack over the fixture art pack (ROBO-280). A name starting
with `pl-` loads the test Polish tests/data/pl.po (its .cfg or script, ROBO-021); `{tests}` there is this folder.

Usage: screenshots.py <bv2> <scratch dir> <name> [--update]
Passes and deletes the client's pref dir (screenshots included) when at most MAX_CHANGED of the pixels differ by more
than CHANNEL_TOLERANCE in a channel. On a failure it keeps <scratch>/<name>-actual.png and <name>-diff.png (changed
pixels red) for the CI artifact. --update writes the golden instead.
"""
import os
import shutil
import struct
import sys
import zlib

import art_pack_fixture
from autotest_client import run_client

CHANNEL_TOLERANCE = 24  # per channel, 0-255: absorbs rasterizer rounding
MAX_CHANGED = 0.005  # fraction of pixels


def write_png(path, width, height, rows):
    """8-bit RGB PNG, filter 0 on every row"""
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    pixels = zlib.compress(b"".join(b"\0" + row for row in rows), 9)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", pixels) + chunk(b"IEND", b""))


def unfilter(kind, line, prior, bpp):
    """Undoes a PNG row filter (0 none, 1 sub, 2 up, 3 average, 4 Paeth) in place; prior is the row above"""
    if kind == 2:
        line[:] = bytes((x + b) & 255 for x, b in zip(line, prior))
    elif kind:
        for i, b in enumerate(prior):
            a, c = (line[i - bpp], prior[i - bpp]) if i >= bpp else (0, 0)
            if kind == 1:
                predicted = a
            elif kind == 3:
                predicted = (a + b) // 2
            else:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                predicted = a if pa <= pb and pa <= pc else b if pb <= pc else c
            line[i] = (line[i] + predicted) & 255


def read_png(path):
    """(width, height, rows of RGB bytes, top row first) of an 8-bit PNG: the goldens (RGB) and the client's screenshots (SDL
    writes RGBA; the alpha is dropped)"""
    data = open(path, "rb").read()
    pos, idat = 8, b""
    while pos < len(data):
        length, = struct.unpack_from(">I", data, pos)
        kind, body = data[pos + 4:pos + 8], data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            width, height, depth, color = struct.unpack_from(">IIBB", body)
            if depth != 8 or color not in (2, 6):
                raise ValueError(f"{path}: not 8-bit RGB or RGBA")
            bpp = 3 if color == 2 else 4
        elif kind == b"IDAT":
            idat += body
        pos += length + 12
    raw, stride, rows, prior = zlib.decompress(idat), width * bpp + 1, [], bytes(width * bpp)
    for y in range(height):
        line = bytearray(raw[y * stride + 1:(y + 1) * stride])
        unfilter(raw[y * stride], line, prior, bpp)
        prior = bytes(line)
        rgb = bytearray(width * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = line[0::bpp], line[1::bpp], line[2::bpp]
        rows.append(bytes(rgb))
    return width, height, rows


def compare(actual, golden):
    """(fraction of changed pixels, diff rows: changed pixels red, the rest the golden dimmed)"""
    (width, height, rows), (gw, gh, grows) = actual, golden
    if (width, height) != (gw, gh):
        return 1.0, None
    changed, diff = 0, []
    for row, grow in zip(rows, grows):
        out = bytearray(len(row))
        for x in range(0, len(row), 3):
            if max(abs(row[x] - grow[x]), abs(row[x + 1] - grow[x + 1]), abs(row[x + 2] - grow[x + 2])) > CHANNEL_TOLERANCE:
                changed += 1
                out[x] = 255
            else:
                out[x:x + 3] = bytes(c // 3 for c in grow[x:x + 3])
        diff.append(bytes(out))
    return changed / (width * height), diff


def main():
    exe, scratch, name = sys.argv[1], sys.argv[2], sys.argv[3]
    here = os.path.dirname(os.path.abspath(__file__))
    script, golden = os.path.join(here, "golden", name + ".txt"), os.path.join(here, "golden", name + ".png")
    pref = os.path.join(scratch, name)
    config = os.path.join(here, "golden", name + ".cfg")  # config lines for this shot only, e.g. the window size
    extra = open(config).read().replace("{tests}", here) if os.path.exists(config) else ""  # {tests}: this folder
    if name.startswith("art-pack-"):  # the client finds the fixture through BV2_DATA_DIR (ADR 0069)
        os.environ["BV2_DATA_DIR"] = art_pack_fixture.pack_dir(os.path.join(here, "..", "content", "base-pack.tsv"),
                                                               os.path.join(scratch, name + "-pack"))
    args, files = [], None
    if name == "theme-pack":
        args = ["--pack", "theme"]
        files = art_pack_fixture.theme_pref_files(os.path.join(here, "..", "content", "base-pack.tsv"),
                                                  os.path.join(scratch, name + "-files"))
    if "{tests}" in open(script).read():  # a script that loads a test file (pl-options sets languageFile)
        script = os.path.join(scratch, name + ".txt")
        os.makedirs(scratch, exist_ok=True)
        with open(script, "w") as f:
            f.write(open(os.path.join(here, "golden", name + ".txt")).read().replace("{tests}", here))
    returncode, out = run_client(exe, pref, script, "r_showStats false\n" + extra, args, own_xvfb=True,
                                 pref_files=files)  # no FPS counter
    shot = os.path.join(pref, "screenshots", name + ".png")
    if returncode != 0 or not os.path.exists(shot):
        print(out[-4000:])
        print(f"FAIL: exit code {returncode}, screenshot {'saved' if os.path.exists(shot) else 'missing'}")
        return 1
    # ROBO-318: the screenshot command also writes the drawn texts with their boxes (tools/lang-kit.py reads them)
    texts = shot[:-4] + ".texts.tsv"
    rows = [line.split("\t") for line in open(texts, encoding="latin-1").read().split("\n") if line] if os.path.exists(texts) else []
    if not rows or any(len(r) != 5 for r in rows) or (name == "main-menu" and not any(
            r[0] == "Quit" and int(r[1]) > 0 for r in rows)):
        print(f"FAIL: {texts} missing, malformed, or (main-menu) without the boxed Quit tab")
        return 1
    actual = read_png(shot)
    if os.environ.get("RV2_TEST_ART_PACK") and name.startswith("art-pack-"):  # the real pack (ROBO-315): no golden
        write_png(os.path.join(scratch, name + "-real.png"), *actual)
        missing = art_pack_fixture.missing_assets(out)
        print("\n".join(missing) if missing else f"ok: {name} on the real art pack, kept {scratch}/{name}-real.png")
        return 1 if missing else 0
    if "--update" in sys.argv:
        write_png(golden, *actual)
        print(f"wrote {golden}")
        return 0
    if os.path.exists(golden):
        fraction, diff = compare(actual, read_png(golden))
        if fraction <= MAX_CHANGED:
            shutil.rmtree(pref)
            print(f"ok: {name}: {fraction:.4%} of the pixels changed")
            return 0
        print(f"FAIL: {name}: {fraction:.4%} of the pixels changed (limit {MAX_CHANGED:.2%})")
        if diff:
            write_png(os.path.join(scratch, name + "-diff.png"), actual[0], actual[1], diff)
            print(f"kept {scratch}/{name}-diff.png")
    else:
        print(f"FAIL: no golden {golden}; run with --update to create it")
    write_png(os.path.join(scratch, name + "-actual.png"), *actual)
    print(f"kept {scratch}/{name}-actual.png")
    return 1


if __name__ == "__main__":
    sys.exit(main())
