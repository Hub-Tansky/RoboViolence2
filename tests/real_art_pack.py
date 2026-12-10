#!/usr/bin/env python3
"""The pinned art pack for tests (ROBO-315): download the pack game/src/ArtPack.cpp pins, check it against the pin and
the base pack, and unpack it, so the art-pack tests can run on the real pack instead of the fixture.

Usage: real_art_pack.py <out dir> [--cache <dir>] [--pin <ArtPack.cpp>]
Downloads RV2_ART_PACK_URL into the cache (kept while its SHA-256 matches), checks RV2_ART_PACK_BYTES and
RV2_ART_PACK_SHA256, unpacks it with tools/safe-extract.py into <out dir> (which then holds main/pack.tsv) and runs
tools/check-pack.py --base content/base-pack.tsv on it. Exit 0 when all pass; then point RV2_TEST_ART_PACK at <out dir>
and run the art-pack tests (art_pack_fixture.pack_dir). Python 3, stdlib only.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys
import urllib.request

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def read_pin(path):
    """{"version", "url", "sha256", "bytes"} from the #define lines of ArtPack.cpp"""
    text = open(path, encoding="utf-8").read()
    pin = {}
    for key, name in (("version", "VERSION"), ("url", "URL"), ("sha256", "SHA256")):
        m = re.search(rf'^#define RV2_ART_PACK_{name} "([^"]*)"', text, re.M)
        if not m:
            raise ValueError(f"no RV2_ART_PACK_{name} in {path}")
        pin[key] = m.group(1)
    m = re.search(r"^#define RV2_ART_PACK_BYTES ([0-9.]+)", text, re.M)
    if not m:
        raise ValueError(f"no RV2_ART_PACK_BYTES in {path}")
    pin["bytes"] = int(float(m.group(1)))
    return pin


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 16), b""):
            h.update(block)
    return h.hexdigest()


def fetch(pin, cache):
    """The archive in the cache, downloaded unless a copy with the pinned SHA-256 is there; (path, problem or None)"""
    os.makedirs(cache, exist_ok=True)
    archive = os.path.join(cache, f"rv2-art-{pin['version']}.tar.gz")
    if not (os.path.exists(archive) and sha256(archive) == pin["sha256"]):
        print(f"downloading {pin['url']}")
        with urllib.request.urlopen(pin["url"], timeout=120) as r, open(archive + ".part", "wb") as f:
            got = 0
            while block := r.read(1 << 16):  # stop past the pinned size: a wrong URL can't fill the disk
                got += len(block)
                if got > pin["bytes"]:
                    break
                f.write(block)
        os.replace(archive + ".part", archive)
    size, digest = os.path.getsize(archive), sha256(archive)
    if digest != pin["sha256"]:
        return archive, f"SHA-256 {digest}, the pin says {pin['sha256']}"
    if size != pin["bytes"]:
        return archive, f"{size} bytes, the pin says {pin['bytes']} (the download progress uses it)"
    return archive, None


def main(argv):
    out = argv[1]
    cache = argv[argv.index("--cache") + 1] if "--cache" in argv else out + "-cache"
    pin_file = argv[argv.index("--pin") + 1] if "--pin" in argv else os.path.join(ROOT, "game", "src", "ArtPack.cpp")
    pin = read_pin(pin_file)
    archive, problem = fetch(pin, cache)
    if problem:
        print(f"FAIL: art pack {pin['version']}: {problem}")
        return 1
    shutil.rmtree(out, ignore_errors=True)
    r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "safe-extract.py"), archive, out])
    if r.returncode != 0 or not os.path.isfile(os.path.join(out, "main", "pack.tsv")):
        print(f"FAIL: art pack {pin['version']}: could not unpack main/pack.tsv from {archive}")
        return 1
    base = os.path.join(ROOT, "content", "base-pack.tsv")
    r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "check-pack.py"), os.path.join(out, "main"),
                        "--base", base])
    if r.returncode != 0:
        print(f"FAIL: art pack {pin['version']} fails check-pack.py --base")
        return 1
    print(f"ok: art pack {pin['version']} ({pin['bytes']} bytes) matches its pin and passes check-pack.py, in {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
