"""packaging/make_msix.py fills the Microsoft Store package (ADR ROBO-496): the client and the pinned art are in, the
servers are not, another art archive stops it, and the version is one the Store takes. makeappx itself runs in CI
(store-package). Usage: test_store_package.py <scratch dir>
"""
import hashlib
import json
import pathlib
import shutil
import struct
import sys
import tarfile
import xml.etree.ElementTree as ET
import zipfile

root = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "packaging"))
import make_msix  # noqa: E402

scratch = pathlib.Path(sys.argv[1]) / "store-package"
shutil.rmtree(scratch, ignore_errors=True)
scratch.mkdir(parents=True)
failures = []


def check(ok, message):
    if not ok:
        failures.append(message)


def stops(what, call, *args):
    try:
        call(*args)
    except SystemExit:
        return
    failures.append(what)


# The version: rises with every release, first part above 0, last part 0
versions = [make_msix.store_version(v) for v in ("0.0.0-dev", "v0.0.9", "v0.0.10", "v0.1.0", "v1.0.0", "v1.2.3")]
check(versions == [(1, 0, 0, 0), (1, 0, 9, 0), (1, 0, 10, 0), (1, 1, 0, 0), (2, 0, 0, 0), (2, 2, 3, 0)], f"versions: {versions}")
for bad in ("main", "v1.2", "v1.2.70000"):
    stops(f"version {bad} is accepted", make_msix.store_version, bad)

# A stand-in for the Windows package, with everything make-package.py puts in it
name = "roboviolence2-win-x64-msvc"
servers = ["roboviolence-server.exe", "roboviolence-master.exe", "master.db", "web.db", "run-client.cmd", "run-server.cmd"]
with zipfile.ZipFile(scratch / f"{name}.zip", "w") as z:
    for f in ["roboviolence.exe", "LICENSE.txt", "NOTICE.txt", "licenses/sqlite3.txt", "main/LaunchScript/CTF.cfg", *servers]:
        z.writestr(f"{name}/{f}", f)


def art_archive(file, names):
    pack = scratch / file
    for f in names:
        (pack / f).parent.mkdir(parents=True, exist_ok=True)
        (pack / f).write_text(f)
    archive = scratch / f"{file}.tar.gz"
    with tarfile.open(archive, "w:gz") as tar:
        for child in sorted(pack.iterdir()):
            tar.add(child, child.name)
    return archive, hashlib.sha256(archive.read_bytes()).hexdigest()


def stage(archive, sha256, folder):
    out = scratch / folder
    out.mkdir()
    identity = json.loads((root / "packaging/windows/store.json").read_text())
    identity["publisherDisplayName"] = 'A & "B"'  # must reach the XML escaped
    make_msix.stage_package(scratch / f"{name}.zip", archive, out, "v0.1.2", ("31", "", sha256), identity)
    return out


art, sha256 = art_archive("art", make_msix.ART_FILES)
out = stage(art, sha256, "stage")
for f in ("roboviolence.exe", "LICENSE.txt", "NOTICE.txt", "licenses/sqlite3.txt", "main/LaunchScript/CTF.cfg",
          *("packs/robo_art/" + f for f in make_msix.ART_FILES)):
    check((out / f).is_file(), f"the package lacks {f}")
check(not [f for f in servers if (out / f).exists()], "the package holds server files")
check((out / "packs/robo_art/VERSION").read_text().strip() == "31", "the art pack's VERSION is not the pin's")

stops("an art pack with another hash is accepted", stage, art, "0" * 64, "wrong-hash")
stops("an incomplete art pack is accepted", stage, *art_archive("short", make_msix.ART_FILES[:-1]), "short-stage")
no_pin = scratch / "ArtPack.cpp"
no_pin.write_text('#define RV2_ART_PACK_VERSION "31"\n')
stops("a pin without a SHA-256 is accepted", make_msix.art_pin, no_pin)
find_originals, make_msix.original_files = make_msix.original_files, lambda _: ["main/x.wav"]
stops("a package with an original BV2 file is accepted", stage, art, sha256, "original-stage")
make_msix.original_files = find_originals
version, url, pinned = make_msix.art_pin()
check(version in url and len(pinned) == 64, f"art pin: {version} {url} {pinned}")

# The manifest: filled in, and its icons exist at the size their name says
text = (out / "AppxManifest.xml").read_text(encoding="utf-8")
check("@" not in text, "AppxManifest.xml has an unfilled field")
ns = {"f": "http://schemas.microsoft.com/appx/manifest/foundation/windows10",
      "uap": "http://schemas.microsoft.com/appx/manifest/uap/windows10"}
package = ET.fromstring(text.encode())
check(package.find("f:Identity", ns).get("Version").split(".") == ["1", "1", "2", "0"], "the manifest has another version")
check(package.find("f:Properties/f:PublisherDisplayName", ns).text == 'A & "B"', "the publisher name is not escaped")
app = package.find("f:Applications/f:Application", ns)
check((out / app.get("Executable")).is_file(), "the manifest starts a program the package lacks")
visual = app.find("uap:VisualElements", ns)
logos = {package.find("f:Properties/f:Logo", ns).text: 50, visual.get("Square44x44Logo"): 44, visual.get("Square150x150Logo"): 150}
sizes = {logo.replace("\\", "/"): size for logo, size in logos.items()}
sizes.update({f.replace(".png", ".scale-200.png"): 2 * size for f, size in sizes.items()})
sizes.update({f"Assets/Square44x44Logo.targetsize-{n}_altform-unplated.png": n for n in make_msix.UNPLATED_SIZES})
for f, size in sizes.items():
    data = (out / f).read_bytes() if (out / f).is_file() else b""
    check(data[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", data[16:24]) == (size, size), f"{f} is not a {size} px PNG")

for f in failures:
    print("FAIL", f)
if failures:
    sys.exit(1)
print("ok: store package")
