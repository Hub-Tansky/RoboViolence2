#!/usr/bin/env python3
"""Write placeholder game data for development and CI: no original assets.

Reads the base pack manifest content/base-pack.tsv (the files the game loads at startup, ADR 0065) and writes, under <out>/:
  - a solid-colour PNG (same size and depth) for every required texture,
  - a short silent WAV (same format) for every required sound,
  - an empty but valid .DKO model for every required model,
  - the manifest itself as <out>/pack.tsv, so the placeholder data root is the base pack.
No maps: the game's own maps (content/maps) serve tests and CI too (ROBO-330). Music (.ogg) is not generated: only the client plays it, and no encoder is available here.
Usage: gen-placeholder-content.py <out-dir> [--manifest FILE]
Python 3, stdlib only.
"""
import os
import re
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_MANIFEST = os.path.join(ROOT, "content", "base-pack.tsv")


def colour(name):
    h = zlib.crc32(name.encode()) & 0xFFFFFF
    return 64 + (h & 0x7F), 64 + ((h >> 8) & 0x7F), 64 + ((h >> 16) & 0x7F)


def png(name, w, h, bpp):
    r, g, b = colour(name)
    px = bytes([r, g, b]) if bpp == 24 else bytes([r, g, b, 255])

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    header = struct.pack(">IIBBBBB", w, h, 8, 2 if bpp == 24 else 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress((b"\0" + px * w) * h))
            + chunk(b"IEND", b""))


def wav(ch, rate, bits):
    frames = max(1, rate // 20)
    silence = (b"\x80" if bits == 8 else b"\x00" * (bits // 8)) * (frames * ch)
    fmt = struct.pack("<HHIIHH", 1, ch, rate, rate * ch * bits // 8, ch * bits // 8, bits)
    body = b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(silence)) + silence
    return b"RIFF" + struct.pack("<I", len(body)) + body


def dko():
    # version chunk (0x0000, short 2), time info (0x0001, 3 shorts), end (0x0900)
    return struct.pack("<hh", 0x0000, 2) + struct.pack("<hhhh", 0x0001, 0, 0, 1) + struct.pack("<h", 0x0900)


def required_rows(manifest):
    """(file, format, source) per manifest row; file is relative to the pack root (ADR 0065)."""
    header = None
    for line in open(manifest, encoding="utf-8"):
        if line.startswith("#") or not line.strip():
            continue
        cols = line.rstrip("\n").split("\t")
        if header is None:
            header = cols
            continue
        row = dict(zip(header, cols))
        yield row["file"], row["format"], row["source"]


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args:
        print(__doc__)
        return 2
    out = args[0]
    manifest = DEFAULT_MANIFEST
    if "--manifest" in sys.argv:
        manifest = sys.argv[sys.argv.index("--manifest") + 1]
    # content/ holds only languages and scripts; main/ in the runtime dir is the game's data root
    counts, skipped = {}, []
    for rel, typ, source in required_rows(manifest):
        # the runtime main/ dir is `out` itself, the pack root
        dest = os.path.join(out, rel)
        name = rel.split("/", 1)[1]  # the name below the type folder, as before ADR 0065: it seeds the colour
        ext = os.path.splitext(rel)[1].lower()
        if source != "generated placeholder":  # a real file (content/textures, content/fonts) or `missing`
            skipped.append(name)
            continue
        if ext == ".png":
            m = re.match(r"PNG (\d+)×(\d+)×(\d+)", typ)
            data = png(name, int(m[1]), int(m[2]), int(m[3]))
        elif ext == ".wav":
            m = re.match(r"WAV (\d+)ch (\d+) Hz (\d+)-bit", typ)
            data = wav(int(m[1]), int(m[2]), int(m[3]))
        elif ext == ".dko":
            data = dko()
        else:
            skipped.append(name)
            continue
        write(dest, data)
        counts[ext] = counts.get(ext, 0) + 1
    # ROBO-330: older versions of this script wrote four test maps; a build tree they ran in drops them
    for name in ("DM-Placeholder", "TDM-Placeholder", "CTF-Placeholder", "SND-Placeholder"):
        old = os.path.join(out, "maps", name + ".bvm")
        if os.path.isfile(old):
            os.remove(old)
    with open(manifest, "rb") as f:
        write(os.path.join(out, "pack.tsv"), f.read())
    print("placeholder content:", counts, "skipped:", skipped)
    return 0


if __name__ == "__main__":
    sys.exit(main())
