#!/usr/bin/env python3
"""ROBO-021, ROBO-334: tools/lang-literals.py finds hard-coded player text and passes what en.pot or the allow-list covers.

Usage: test_lang_literals.py <scratch dir>
"""
import contextlib
import importlib.util
import io
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("lang_literals", os.path.join(ROOT, "tools", "lang-literals.py"))
ll = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ll)

SOURCE = r'''#include "Lang.h"
// "Commented out text" is not code
/* "Block comment text"
   "spans lines" */
void f()
{
	label("Start game");                 // 7: text
	label(lang::tr("lang_menu_play"));   // a key, no text
	load("main/textures/ui.tga");        // a path
	cvar("cl_playerName");               // an id
	id("FIELD_CYCLE");                   // an all-caps id
	print("\x4> Map %s");                // 12: text with a colour byte
	ch('"'); label("Quit");              // 13: a quote char, then text
	k::text("RESUME", x, y);             // 14: an all-caps word drawn
	printCenterText(4, 2, 6, CString("LOADING")); // 15: drawn inside a CString
	k::text(name(")", "OK"), x, y);      // 16: drawn after a quoted paren
	k::glyph("TAB", x, y); get("RESUME"); // an all-caps id, not drawn
}
'''


def run(args):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = ll.main(args)
    return code, out.getvalue()


def main():
    scratch = os.path.join(sys.argv[1] if len(sys.argv) > 1 else "/tmp", "lang_literals")
    os.makedirs(scratch, exist_ok=True)
    src = os.path.join(scratch, "Fake.cpp")
    with open(src, "w", encoding="utf-8") as f:
        f.write(SOURCE)
    bad = 0
    found = ll.literals(src)
    want = [(7, "Start game"), (12, r"\x4> Map %s"), (13, "Quit"), (14, "RESUME"), (15, "LOADING"), (16, "OK")]
    if found != want:
        print(f"FAIL: literals {found}, want {want}")
        bad += 1

    allow = os.path.join(scratch, "allow.txt")
    ll.sources = lambda: [src]
    ll.ROOT = scratch
    ll.ALLOW = allow
    with open(allow, "w", encoding="utf-8") as f:
        f.write("# comment\nFake.cpp\t\\x4> Map %s\n")
    code, out = run([])
    if code != 1 or 'Fake.cpp:7: hard-coded text "Start game"' not in out or "Map %s" in out:
        print(f"FAIL: unlisted text should fail, allowed text pass ({code}):\n{out}")
        bad += 1
    with open(allow, "a", encoding="utf-8") as f:
        f.write("Fake.cpp\tStart game\nFake.cpp\tQuit\nFake.cpp\tRESUME\nFake.cpp\tLOADING\nFake.cpp\tOK\n")
    code, out = run([])
    if code != 0 or "ok: no hard-coded player text" not in out:
        print(f"FAIL: a fully listed file should pass ({code}):\n{out}")
        bad += 1
    with open(allow, "a", encoding="utf-8") as f:
        f.write("Fake.cpp\tGone text\n")
    code, out = run([])
    if code != 1 or "Gone text is no longer in the source" not in out:
        print(f"FAIL: a stale allow-list line should fail ({code}):\n{out}")
        bad += 1
    if bad:
        return 1
    print("ok: lang-literals")
    return 0


if __name__ == "__main__":
    sys.exit(main())
