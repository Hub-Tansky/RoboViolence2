#!/usr/bin/env python3
"""The L key's files (ROBO-398), on Linux without BV2_PREF_DIR: RoboViolence_<local time>.png and .txt in the pictures
folder, or in the user folder when the pictures folder can't be written; the console prints both full paths. Three
presses, two of them at once: every .txt has its .png.

Usage: test_screenshot_keys.py <bv2> <scratch dir>
"""
import os
import re
import shutil
import subprocess
import sys

from autotest_client import client_command, start_xvfb
from screenshots import read_png

SCRIPT = "expect-scene menu\nhost Rig\nexpect-scene game\nwait 1\nscreenshotstats\nscreenshotstats\nwait 1.1\n"\
         "screenshotstats\nexpect-console .txt\nwait 2\n"


def run(exe, home, blocked):
    """The failures of one run with its own HOME; blocked puts a file where the pictures folder should be"""
    shutil.rmtree(home, ignore_errors=True)
    os.makedirs(os.path.join(home, ".config"))
    with open(os.path.join(home, ".config", "user-dirs.dirs"), "w") as f:
        f.write('XDG_PICTURES_DIR="$HOME/Pictures"\n')
    if blocked:
        open(os.path.join(home, "Pictures"), "w").close()
    script = os.path.join(home, "script.txt")
    with open(script, "w") as f:
        f.write(SCRIPT)
    cmd, env = client_command(exe, home, script)
    for name in ("BV2_PREF_DIR", "XDG_DATA_HOME", "XDG_CONFIG_HOME"):
        env.pop(name, None)
    xvfb, env["DISPLAY"] = start_xvfb()
    env.update(HOME=home, SDL_VIDEO_DRIVER="x11")
    try:
        r = subprocess.run(cmd, env=env, cwd=os.path.dirname(exe), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=80)
    finally:
        xvfb.terminate()
        xvfb.wait()
    out = r.stdout.decode(errors="replace")
    folder = os.path.join(home, *([".local", "share", "RoboViolence", "screenshots"] if blocked else
                                  ["Pictures", "Screenshots", "RoboViolence"]))
    saved = set(re.findall(r"^> saved (.*)$", out, re.M))
    stems = {path[:-4] for path in saved}
    if r.returncode != 0 or len(stems) < 2 or saved != {s + ext for s in stems for ext in (".png", ".txt")} \
            or {os.path.dirname(s) for s in stems} != {folder}:
        return [f"exit code {r.returncode}, saved {sorted(saved)}, want .png and .txt pairs in {folder}\n{out[-2000:]}"]
    failures = []
    for stem in stems:
        if not re.fullmatch(r"RoboViolence_\d{4}-\d\d-\d\d_\d\d-\d\d-\d\d", os.path.basename(stem)):
            failures.append(f"file name {stem}")
        if read_png(stem + ".png")[:2] != (1024, 768):
            failures.append(f"{stem}.png is not the 1024 x 768 frame")
        if not open(stem + ".txt", encoding="latin-1").read().startswith("Rig\n"):
            failures.append(f"{stem}.txt doesn't start with the map name")
    return failures


def main():
    exe, scratch = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    failures = [f"{name}: {f}" for name, blocked in (("pictures", False), ("blocked", True))
                for f in run(exe, os.path.join(scratch, "screenshot-keys-" + name), blocked)]
    print("\n".join("FAIL: " + f for f in failures) or "ok: screenshot keys")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
