"""packaging/make_deb.py builds a .deb that apt can install: FHS layout, modes, version mapping, Depends (ADR 0031).

Builds the package from this build's `cmake --install` in a scratch folder and reads it back with dpkg-deb; its
share/roboviolence/main must hold exactly what runtime/main holds, so the install rules and the packages can't drift apart.
Linux client builds with dpkg-dev only. Usage: test_make_deb.py <build dir> <scratch dir>
"""
import importlib.util
import os
import pathlib
import shutil
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "packaging"))  # make_deb imports l10n from its folder
spec = importlib.util.spec_from_file_location("make_deb", root / "packaging" / "make_deb.py")
make_deb = importlib.util.module_from_spec(spec)
spec.loader.exec_module(make_deb)
failures = []


def check(ok, message):
    if not ok:
        failures.append(message)


def dpkg_deb(*args):
    return subprocess.run(["dpkg-deb", *map(str, args)], capture_output=True, text=True, check=True).stdout


# Versions: tags and the dev build map to versions dpkg orders as releases are ordered
for tag, expected in (("v0.0.2", "0.0.2"), ("v0.1.0-rc1", "0.1.0~rc1"), ("0.0.0-dev", "0.0.0~dev")):
    check(make_deb.deb_version(tag) == expected, f"deb_version({tag!r}) is {make_deb.deb_version(tag)!r}, not {expected!r}")
try:
    make_deb.deb_version("vX")
    failures.append("deb_version('vX') accepted a version dpkg refuses")
except SystemExit:
    pass
older = subprocess.run(["dpkg", "--compare-versions", make_deb.deb_version("v0.1.0-rc1"), "lt", make_deb.deb_version("v0.1.0")])
check(older.returncode == 0, "0.1.0~rc1 does not sort before 0.1.0")

build, scratch = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]) / "make_deb"
shutil.rmtree(scratch, ignore_errors=True)
(scratch / "licenses").mkdir(parents=True)
(scratch / "licenses" / "sqlite3.txt").write_text("stand-in\n")
for f in ("LICENSE-ART.txt", "TRADEMARKS.md"):  # make-package.py LEGAL, staged into licenses/
    shutil.copy2(root / "packaging" / "legal" / f, scratch / "licenses")
deb = make_deb.build_deb(build, scratch / "licenses", scratch / "test.deb", "v0.1.0-rc1")

entries = {}
for line in dpkg_deb("-c", deb).splitlines():  # "-rwxr-xr-x root/root 1234 2026-10-22 12:00 ./usr/games/roboviolence"
    fields = line.split(None, 5)
    entries[fields[5].removeprefix(".")] = (fields[0], fields[1])
for path, mode in (("/usr/games/roboviolence", "-rwxr-xr-x"), ("/usr/games/roboviolence-server", "-rwxr-xr-x"),
                   ("/usr/share/roboviolence/main/LaunchScript/CTF.cfg", "-rw-r--r--"),
                   ("/usr/share/applications/com.roboviolence.RoboViolence2.desktop", "-rw-r--r--"),
                   ("/usr/share/metainfo/com.roboviolence.RoboViolence2.metainfo.xml", "-rw-r--r--"),
                   ("/usr/share/icons/hicolor/128x128/apps/com.roboviolence.RoboViolence2.png", "-rw-r--r--"),
                   ("/usr/share/doc/roboviolence2/copyright", "-rw-r--r--"),
                   ("/usr/share/doc/roboviolence2/NOTICE.txt", "-rw-r--r--"),
                   ("/usr/share/doc/roboviolence2/LICENSE.txt", "-rw-r--r--"),
                   ("/usr/share/doc/roboviolence2/licenses/LICENSE-ART.txt", "-rw-r--r--"),
                   ("/usr/share/doc/roboviolence2/licenses/TRADEMARKS.md", "-rw-r--r--"),
                   ("/usr/share/doc/roboviolence2/changelog.gz", "-rw-r--r--"),
                   ("/usr/share/doc/roboviolence2/licenses/sqlite3.txt", "-rw-r--r--")):
    check(entries.get(path, ("missing",))[0] == mode, f"{path}: {entries.get(path, ('missing',))[0]}, expected {mode}")
check("License: GPL-3+" in make_deb.COPYRIGHT and "License: LicenseRef-RV2-Art" in make_deb.COPYRIGHT,
      "copyright does not list both the GPL and the art licence")
check(all(owner == "root/root" for _, owner in entries.values()), "files not owned by root/root")
check(not any("roboviolence-master" in p for p in entries), "roboviolence-master is in the .deb (it belongs to the .tar.gz)")
runtime_main = build / "runtime" / "main"
expected = {"/usr/share/roboviolence/main/" + (pathlib.Path(d) / f).relative_to(runtime_main).as_posix()
            for d, _, files in os.walk(runtime_main, followlinks=True) for f in files}  # through the links to content/
installed = {p for p, (mode, _) in entries.items() if p.startswith("/usr/share/roboviolence/main/") and not mode.startswith("d")}
check(installed == expected, f"share/roboviolence/main differs from runtime/main: missing {sorted(expected - installed)}, "
                             f"extra {sorted(installed - expected)}")

check(dpkg_deb("-f", deb, "Package").strip() == "roboviolence2", "Package is not roboviolence2")
check(dpkg_deb("-f", deb, "Version").strip() == "0.1.0~rc1", "Version is not 0.1.0~rc1")
# ROBO-320: the summary comes from packaging/l10n/installer.pot
check(dpkg_deb("-f", deb, "Description").splitlines()[0].strip() == make_deb.deb_summary(), "Description is not installer.pot's deb_summary")
depends = dpkg_deb("-f", deb, "Depends")
check(all(p in depends for p in ("libc6", "libvulkan1", "curl")) and "unzip" not in depends, f"Depends lacks libc6, libvulkan1 or curl, or still has unzip: {depends}")

unpacked = scratch / "unpacked"
dpkg_deb("-x", deb, unpacked)
desktop = (unpacked / "usr/share/applications/com.roboviolence.RoboViolence2.desktop").read_text()
check("\nExec=/usr/games/roboviolence\n" in desktop, ".desktop does not start /usr/games/roboviolence")

if failures:
    sys.exit("FAIL " + "\nFAIL ".join(failures))
print("ok: .deb layout, modes, version, Depends and launcher")
