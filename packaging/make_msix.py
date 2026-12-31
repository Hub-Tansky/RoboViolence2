#!/usr/bin/env python3
"""Builds the Microsoft Store package from the Windows package (ADR ROBO-496).

Usage: make_msix.py <roboviolence2-win-x64-msvc.zip> <out dir> <version> [--art <art pack archive>]

Writes <out dir>/store-roboviolence2-x64.msix, unsigned: the Store signs it. It holds the client, main/, the licences and
the art pack pinned in game/src/ArtPack.cpp (packs/robo_art, where the game looks first, ADR ROBO-380), and no servers.
Without --art the pinned pack is downloaded. The identity is packaging/windows/store.json.
Needs makepri and makeappx from the Windows SDK. Fails if the art pack isn't the pinned one, a file is missing or a file
is an original BV2 asset (ADR ROBO-261).
"""
import argparse
import hashlib
import importlib.util
import json
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
import zipfile
from pathlib import Path
from xml.sax.saxutils import escape

from l10n import english

PACKAGING = Path(__file__).resolve().parent
ICONS = PACKAGING / "icons"
PACKAGE = "store-roboviolence2-x64.msix"  # not roboviolence2-*: the release job collects those
CLIENT_FILES = ("roboviolence.exe", "LICENSE.txt", "NOTICE.txt")
CLIENT_DIRS = ("main", "licenses")
ART_FILES = ("main/pack.tsv", "main/sounds/CREDITS.txt", "LICENSE-ART.txt", "NOTICE.txt", "TRADEMARKS.md")
UNPLATED_SIZES = (16, 24, 32, 48, 256)  # the taskbar's and Start's icon sizes, from the hicolor tree


def store_version(version):
    """The four parts of a release's package version: v0.1.2 is (1, 1, 2, 0). The Store wants a first part above 0 and a
    last part of 0, so every release's first part is one higher; a suffix (-dev, -rc1) is dropped."""
    m = re.fullmatch(r"v?(\d+)\.(\d+)\.(\d+)(-.+)?", version)
    if not m:
        sys.exit(f"{version} is not a release version (v1.2.3)")
    parts = (int(m[1]) + 1, int(m[2]), int(m[3]), 0)
    if max(parts) > 65535:
        sys.exit(f"{version}: a part is too large for a package version")
    return parts


def art_pin(source=PACKAGING.parent / "game" / "src" / "ArtPack.cpp"):
    """(version, url, sha256) of the art pack this game version uses"""
    text = source.read_text(encoding="utf-8")
    pin = [re.search(rf'^#define RV2_ART_PACK_{key} "([^"]+)"', text, re.M) for key in ("VERSION", "URL", "SHA256")]
    if None in pin:
        sys.exit(f"{source} has no complete art pack pin")
    return tuple(m[1] for m in pin)


def original_files(stage):
    """make-package.py's check, on the finished package: the art is added after the Windows package passed it"""
    spec = importlib.util.spec_from_file_location("make_package", PACKAGING / "make-package.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.original_files(stage)


def add_art(archive, dest, version, sha256):
    """Unpacks the complete, unmodified art pack into dest, with the VERSION file the game compares with its pin"""
    have = hashlib.sha256(archive.read_bytes()).hexdigest()
    if have != sha256:
        sys.exit(f"{archive} has SHA-256 {have}, this version needs art pack {version}, {sha256}")
    with tarfile.open(archive) as tar:
        tar.extractall(dest, filter="data")
    missing = [f for f in ART_FILES if not (dest / f).is_file()]
    if missing:
        sys.exit(f"{archive} is not a complete art pack, it lacks {', '.join(missing)}")
    (dest / "VERSION").write_text(version + "\n")


def manifest(version, identity):
    fields = {
        "NAME": identity["name"],
        "PUBLISHER": identity["publisher"],
        "PUBLISHER_DISPLAY_NAME": identity["publisherDisplayName"],
        "DISPLAY_NAME": identity["displayName"],
        "DESCRIPTION": english("store")["store_summary"],
        "VERSION": ".".join(map(str, store_version(version))),
    }
    text = (PACKAGING / "windows" / "AppxManifest.xml.in").read_text(encoding="utf-8")
    return re.sub(r"@([A-Z_]+)@", lambda m: escape(fields[m[1]], {'"': "&quot;"}) if m[1] in fields else m[0], text)


def stage_package(windows_zip, art, stage, version, pin, identity):
    """Fills the empty folder stage with everything the package holds except resources.pri"""
    with tempfile.TemporaryDirectory() as tmp:
        with zipfile.ZipFile(windows_zip) as z:
            z.extractall(tmp)
        source = Path(tmp) / Path(windows_zip).stem
        for f in CLIENT_FILES:
            shutil.copy2(source / f, stage)
        for d in CLIENT_DIRS:
            shutil.copytree(source / d, stage / d)
    art_version, _, art_sha256 = pin
    add_art(Path(art), stage / "packs" / "robo_art", art_version, art_sha256)
    shutil.copytree(ICONS / "store", stage / "Assets")
    for n in UNPLATED_SIZES:
        shutil.copy2(ICONS / "hicolor" / f"{n}x{n}" / "apps" / "com.roboviolence.RoboViolence2.png",
                     stage / "Assets" / f"Square44x44Logo.targetsize-{n}_altform-unplated.png")
    (stage / "AppxManifest.xml").write_text(manifest(version, identity), encoding="utf-8")
    originals = original_files(stage)
    if originals:
        sys.exit(f"the package holds original BV2 files, which may not be redistributed: {', '.join(originals)}")


def sdk_tool(name):
    """The newest Windows SDK's x64 <name>.exe"""
    found = list(Path(r"C:\Program Files (x86)\Windows Kits\10\bin").glob(f"10.*/x64/{name}.exe"))
    if not found:
        sys.exit(f"no {name}.exe: install the Windows SDK")
    return max(found, key=lambda p: [int(n) for n in p.parent.parent.name.split(".")])


def run(*cmd):
    subprocess.run([str(c) for c in cmd], check=True)


def build(stage, work, package):
    """resources.pri names the icon sizes; it is made from a folder with only the manifest and the icons, so it doesn't
    index the game's files"""
    index, config = work / "index", work / "priconfig.xml"
    index.mkdir()
    shutil.copy2(stage / "AppxManifest.xml", index)
    shutil.copytree(stage / "Assets", index / "Assets")
    run(sdk_tool("makepri"), "createconfig", "/cf", config, "/dq", "en-US", "/o")
    # The default configuration splits sizes and languages into extra packs, for bundles only
    config.write_text(re.sub(r"<packaging>.*?</packaging>", "", config.read_text(encoding="utf-8"), flags=re.S), encoding="utf-8")
    run(sdk_tool("makepri"), "new", "/pr", index, "/cf", config, "/mn", index / "AppxManifest.xml",
        "/of", stage / "resources.pri", "/o")
    run(sdk_tool("makeappx"), "pack", "/d", stage, "/p", package, "/o")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("windows_zip", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("version")
    parser.add_argument("--art", type=Path)
    args = parser.parse_args()
    pin = art_pin()
    identity = json.loads((PACKAGING / "windows" / "store.json").read_text(encoding="utf-8"))
    args.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        art = args.art
        if not art:
            art = work / "art.tar.gz"
            with urllib.request.urlopen(pin[1], timeout=120) as r, open(art, "wb") as f:
                shutil.copyfileobj(r, f)
        stage = work / "stage"
        stage.mkdir()
        stage_package(args.windows_zip, art, stage, args.version, pin, identity)
        build(stage, work, args.out / PACKAGE)
    print(args.out / PACKAGE)


if __name__ == "__main__":
    main()
