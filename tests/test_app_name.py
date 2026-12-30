"""Every place an OS shows the client's name says "Robo Violence 2", not the binary's name roboviolence, and no old name bv2 (ROBO-474).

macOS: Info.plist.in (menu bar) and the bundle name in the package and .dmg (Finder, Launchpad, Dock), which
run-client.sh must start. Windows: the exe's FileDescription/ProductName (Task Manager, jump list) and the
installer's AppName (Start menu, Apps list). Linux: the .desktop Name, matched to the window by StartupWMClass,
which must equal the SDL app id (X11 WM_CLASS, Wayland app id), as must Icon= and the file's own name.
Python 3, stdlib only.
"""
import pathlib
import re
import sys

NAME = "Robo Violence 2"
root = pathlib.Path(__file__).resolve().parent.parent
packaging = root / "packaging"
failures = []


def check(ok, message):
    if not ok:
        failures.append(message)


def read(path):
    return (packaging / path).read_text(encoding="utf-8")


plist = read("macos/Info.plist.in")
for key in ("CFBundleName", "CFBundleDisplayName"):
    check(f"<key>{key}</key><string>{NAME}</string>" in plist, f"Info.plist.in: {key} is not {NAME}")
app = re.search(r'^APP = "([^"]+)"', read("make-package.py"), re.M)
check(app and app.group(1) == NAME + ".app", f"make-package.py: the bundle is not named {NAME}.app")
check(f'app="{NAME}.app/Contents/MacOS/roboviolence"' in read("scripts/run-client.sh"),
      f"run-client.sh does not start {NAME}.app")

rc = read("windows/bv2.rc.in")
for key in ("FileDescription", "ProductName"):
    check(f'VALUE "{key}", "{NAME}"' in rc, f"bv2.rc.in: {key} is not {NAME}")
check(re.search(rf"^AppName={NAME}$", read("windows/roboviolence2.iss"), re.M), f"roboviolence2.iss: AppName is not {NAME}")

# ROBO-474: every launcher starts the binary CMake builds; the installer names bv2.exe only to delete it on an update
BINARY = re.search(r"set_target_properties\(bv2 PROPERTIES OUTPUT_NAME (\w+)\)", (root / "game/CMakeLists.txt").read_text(encoding="utf-8"))
BINARY = BINARY.group(1) if BINARY else "bv2"
check(BINARY == "roboviolence", f"game/CMakeLists.txt: the client is built as {BINARY}")
for key, value in (("InternalName", BINARY), ("OriginalFilename", BINARY + ".exe")):
    check(f'VALUE "{key}", "{value}"' in rc, f"bv2.rc.in: {key} is not {value}")
iss = read("windows/roboviolence2.iss")
started = re.findall(r'(?:UninstallDisplayIcon=|Filename: "){app}\\([^"\n]+)', iss)
check(len(started) == 4 and set(started) == {BINARY + ".exe"}, f"roboviolence2.iss starts {started}")
old = [line for line in iss.splitlines() if "bv2" in line.lower() and not line.startswith(";")]
check(old == ['Type: files; Name: "{autodesktop}\\Robo Violence 2.lnk"; Check: FileExists(ExpandConstant(\'{app}\\bv2.exe\'))',
              *(f'Type: files; Name: "{{app}}\\{b}.exe"' for b in ("bv2", "bv2dedicated", "bv2master"))],
      f"roboviolence2.iss: an update must delete the three old programs, and nothing else may name them: {old}")
for f in ("run-server.cmd", "run-server.sh", "run-master.cmd", "run-master.sh"):
    check("bv2" not in read("scripts/" + f), f"{f} names an old program (ROBO-475)")
check(f'start "" {BINARY}.exe %*' in read("scripts/run-client.cmd"), f"run-client.cmd does not start {BINARY}.exe")
check(f'exec ./{BINARY} "$@"' in read("scripts/run-client.sh"), f"run-client.sh does not start {BINARY}")

APP_ID = "com.roboviolence.RoboViolence2"  # permanent once on Flathub (ADR ROBO-378)
entries = sorted(p.name for p in (root / "packaging/linux").glob("*.desktop"))
check(entries == [f"{APP_ID}.desktop"], f"packaging/linux holds {entries}, not only {APP_ID}.desktop")
desktop = read(f"linux/{APP_ID}.desktop").splitlines()
for line in (f"Name={NAME}", f"Icon={APP_ID}", f"StartupWMClass={APP_ID}", f"Exec={BINARY}"):
    check(line in desktop, f"{APP_ID}.desktop: no line {line}")
dkw = (root / "engine/zeven/src/dkw.cpp").read_text(encoding="utf-8")
check(f'SDL_SetHint(SDL_HINT_APP_ID, "{APP_ID}")' in dkw, f"dkw.cpp: the SDL app id is not {APP_ID}")

for f in failures:
    print("FAIL", f)
if failures:
    sys.exit(1)
print("ok: the client is named", NAME, "on every OS")
