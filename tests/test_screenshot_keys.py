#!/usr/bin/env python3
"""The L key's files (ROBO-398), on Linux without BV2_PREF_DIR: RoboViolence_<local time>.png and .txt in the pictures
folder, or in the user folder when the pictures folder can't be written; the console prints both full paths.

Usage: test_screenshot_keys.py <bv2> <scratch dir>
"""
import os
import re
import shutil
import subprocess
import sys

from autotest_client import client_command, start_xvfb
from screenshots import read_png

SCRIPT = "expect-scene menu\nhost Rig\nexpect-scene game\nwait 1\nscreenshotstats\nexpect-console .png\n"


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
    saved = sorted(re.findall(r"^> saved (.*)$", out, re.M))
    stem = saved[0][:-4] if saved else ""
    if r.returncode != 0 or saved != [stem + ".png", stem + ".txt"] or os.path.dirname(stem) != folder:
        return [f"exit code {r.returncode}, saved {saved}, want a .png and a .txt in {folder}\n{out[-2000:]}"]
    failures = []
    if not re.fullmatch(r"RoboViolence_\d{4}-\d\d-\d\d_\d\d-\d\d-\d\d", os.path.basename(stem)):
        failures.append(f"file name {stem}")
    if read_png(stem + ".png")[:2] != (1024, 768):
        failures.append("the picture is not the 1024 x 768 frame")
    if not open(stem + ".txt", encoding="latin-1").read().startswith("Rig\n"):
        failures.append("the stats don't start with the map name")
    return failures


def main():
    exe, scratch = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    failures = [f"{name}: {f}" for name, blocked in (("pictures", False), ("blocked", True))
                for f in run(exe, os.path.join(scratch, "screenshot-keys-" + name), blocked)]
    print("\n".join("FAIL: " + f for f in failures) or "ok: screenshot keys")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
