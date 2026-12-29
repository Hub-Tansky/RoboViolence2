#!/usr/bin/env python3
"""tests/real_art_pack.py (ROBO-315), offline: the pin in game/src/ArtPack.cpp parses; a pack served from a file:// URL
passes when it matches its pin and check-pack.py, and fails on a wrong SHA-256, a wrong byte count or no main/pack.tsv."""
import hashlib
import io
import os
import sys
import tarfile
import tempfile

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import art_pack_fixture  # noqa: E402
import real_art_pack  # noqa: E402

failures = 0


def check(name, cond, detail=""):
    global failures
    if not cond:
        print(f"FAIL {name} {detail}")
        failures += 1


def archive(path, with_manifest=True):
    """A one-texture art pack as .tar.gz; returns its bytes"""
    with tempfile.TemporaryDirectory() as src:
        art_pack_fixture.png(os.path.join(src, "main", "textures", "test.png"), 4, 4, [200, 50, 50, 255], False)
        if with_manifest:
            with open(os.path.join(src, "main", "pack.tsv"), "w", encoding="utf-8") as f:
                f.write("id\tfile\ttype\tformat\tauthor\ttool\tlicence\tsource\n"
                        "textures/test_only\ttextures/test.png\ttexture\tPNG 4×4×24\tRV2 tests\ttest\tLicenseRef-RV2-Art\tgenerated\n")
        with tarfile.open(path, "w:gz") as tar:
            tar.add(os.path.join(src, "main"), arcname="main")
    return open(path, "rb").read()


def pin_file(dir, data, url, sha=None, size=None):
    path = os.path.join(dir, "ArtPack.cpp")
    with open(path, "w", encoding="utf-8") as f:
        f.write('#define RV2_ART_PACK_VERSION "99"\n'
                f'#define RV2_ART_PACK_URL "{url}"\n'
                f'#define RV2_ART_PACK_SHA256 "{sha or hashlib.sha256(data).hexdigest()}"\n'
                f"#define RV2_ART_PACK_BYTES {size if size is not None else len(data)}.0\n")
    return path


def run(dir, pin):
    out = io.StringIO()
    stdout, sys.stdout = sys.stdout, out
    try:
        code = real_art_pack.main(["real_art_pack.py", os.path.join(dir, "pack"), "--cache", os.path.join(dir, "cache"),
                                   "--pin", pin])
    finally:
        sys.stdout = stdout
    return code, out.getvalue()


pin = real_art_pack.read_pin(os.path.join(HERE, "..", "game", "src", "ArtPack.cpp"))
check("pin parses", pin["url"].startswith("https://") and len(pin["sha256"]) == 64 and pin["bytes"] > 0, str(pin))

with tempfile.TemporaryDirectory() as d:
    src = os.path.join(d, "rv2-art.tar.gz")
    data = archive(src)
    url = "file://" + src
    code, text = run(d, pin_file(d, data, url))
    check("good pack passes", code == 0, text)
    check("good pack unpacked", os.path.isfile(os.path.join(d, "pack", "main", "pack.tsv")))
    code, text = run(d, pin_file(d, data, url, sha="0" * 64))
    check("wrong SHA-256 fails", code == 1 and "SHA-256" in text, text)
    code, text = run(d, pin_file(d, data, url, size=len(data) + 1))
    check("wrong byte count fails", code == 1 and "bytes" in text, text)

with tempfile.TemporaryDirectory() as d:
    src = os.path.join(d, "rv2-art.tar.gz")
    data = archive(src, with_manifest=False)
    code, text = run(d, pin_file(d, data, "file://" + src))
    check("no pack.tsv fails", code == 1 and "pack.tsv" in text, text)

# Each MISSING prefix is still printed by the client (a fixed typo there would blind the check), and missing_assets
# reports load failures only on the real pack
sources = {"Cannot open texutre file: ": "engine/zeven/src/dkt.cpp", "dks: cannot load ": "engine/zeven/src/dks.cpp",
           "dkf: cannot load ": "engine/zeven/src/dkf.cpp",
           "asset: unknown id ": "game/src/AssetRegistry.cpp"}
for prefix, src in sources.items():
    check(f"{prefix!r} in the MISSING pattern", prefix in art_pack_fixture.MISSING.pattern)
    check(f"{src} prints {prefix!r}", prefix.split("%")[0] in open(os.path.join(HERE, "..", src), errors="replace").read())
log = "x\nCannot open texutre file: main/a.png\ndks: cannot load b.ogg\nok\n"
os.environ.pop("RV2_TEST_ART_PACK", None)
check("fixture: no missing-asset check", art_pack_fixture.missing_assets(log) == [])
os.environ["RV2_TEST_ART_PACK"] = "/nonexistent"
check("real pack: load failures listed",
      art_pack_fixture.missing_assets(log) == ["Cannot open texutre file: main/a.png", "dks: cannot load b.ogg"])
del os.environ["RV2_TEST_ART_PACK"]

print("ok" if failures == 0 else f"{failures} failure(s)")
sys.exit(1 if failures else 0)
