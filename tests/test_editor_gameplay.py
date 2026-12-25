#!/usr/bin/env python3
"""The editor's Gameplay tab (ROBO-337): each spawn row draws the ball glyph in the colour of its spawns on the map
(shared pink, blue, red), and there are no bomb sites. Not a golden: three small marks stay under its tolerance.
Runs on the fixture art pack, whose textures/ui/dot is a white square (tests/art_pack_fixture.py).

Usage: test_editor_gameplay.py <bv2> <scratch dir>
"""
import os
import sys

import art_pack_fixture
from autotest_client import run_client
from screenshots import read_png

MARKS = {"Shared spawn": (212, (255, 0, 255)), "Blue spawn": (258, (47, 123, 255)), "Red spawn": (304, (232, 52, 58))}
MARK_X, TOLERANCE = 598, 24  # the marks' centre in the 1024 x 768 frame


def main():
    exe, scratch = sys.argv[1], sys.argv[2]
    here = os.path.dirname(os.path.abspath(__file__))
    pref = os.path.join(scratch, "editor-gameplay")
    os.environ["BV2_DATA_DIR"] = pref + "-pack"
    art_pack_fixture.make(os.path.join(here, "..", "content", "base-pack.tsv"), pref + "-pack")
    code, out = run_client(exe, pref, os.path.join(here, "autotest", "editor-gameplay.txt"), "r_showStats false\n",
                           own_xvfb=True)
    if code != 0:
        print(out[-4000:])
        return 1
    shot = os.path.join(pref, "screenshots", "editor-gameplay")
    width, height, rows = read_png(shot + ".png")
    texts = [line.split("\t")[0] for line in open(shot + ".texts.tsv", encoding="latin-1")]
    failures = [] if (width, height) == (1024, 768) else [f"frame is {width} x {height}"]
    for label, (y, want) in MARKS.items():
        got = tuple(rows[y][MARK_X * 3:MARK_X * 3 + 3])
        if label not in texts:
            failures.append(f"no row {label}")
        if max(abs(a - b) for a, b in zip(got, want)) > TOLERANCE:
            failures.append(f"{label}: mark is {got}, want {want}")
    failures += [f"row {t} is back" for t in texts if t.startswith("Bomb")]
    print("\n".join("FAIL: " + f for f in failures) or "ok: editor gameplay tab")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
