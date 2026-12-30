#!/usr/bin/env python3
"""Opening the Browse tab again shows the looking text, as Refresh does (ROBO-455). No master, so the list stays empty:
"No servers found." after 5 s on the tab, then "Looking for servers..." right after leaving and reopening it.

Usage: test_browse_looking.py <bv2> <scratch dir>; exits 77 (skip) when another process holds the LAN port
"""
import os
import socket
import sys

from autotest_client import run_client

LOOKING, NONE = "Looking for servers...", "No servers found."
LAN_PORT, SKIP = 11111, 77
SCRIPT = "expect-scene menu\nwait 5\nscreenshot before\nwait 0.5\nmenutab options\nwait 0.5\nmenutab browser\n"\
         "wait 0.5\nscreenshot reopened\nwait 0.5\n"


def main():
    exe, scratch = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    pref, script = os.path.join(scratch, "browse-looking"), os.path.join(scratch, "browse-looking.txt")
    os.makedirs(scratch, exist_ok=True)
    with open(script, "w") as f:
        f.write(SCRIPT)
    # held without SO_REUSEADDR, the client can't look for LAN games: a server on this network would fill the list
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as lan:
        try:
            lan.bind(("", LAN_PORT))
        except OSError as e:
            print(f"SKIP: LAN port {LAN_PORT}: {e}")
            return SKIP
        returncode, out = run_client(exe, pref, script, own_xvfb=True)
    if returncode != 0:
        print(f"{out[-4000:]}\nFAIL: exit code {returncode}")
        return 1
    failures = 0
    for shot, want in (("before", NONE), ("reopened", LOOKING)):
        # the screenshot command also writes the drawn texts, one per line, the text first (ROBO-318)
        with open(os.path.join(pref, "screenshots", shot + ".texts.tsv"), encoding="latin-1") as f:
            drawn = {line.split("\t")[0] for line in f} & {LOOKING, NONE}
        if drawn != {want}:
            print(f"FAIL: {shot}: the empty list says {sorted(drawn)}, want {want!r}")
            failures += 1
    if not failures:
        print("ok: browse looking")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
