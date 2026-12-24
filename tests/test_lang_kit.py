#!/usr/bin/env python3
"""ROBO-318: tools/lang-kit.py matches traced texts to en.pot keys and writes the box and max-length lines; ROBO-321:
its --language option; ROBO-340: --art-pack and the second shot of a screen whose picture is missing.

Usage: test_lang_kit.py <scratch dir>   (the client run itself is tools/lang-kit.py's job, not this test's)
"""
import importlib.util
import os
import shutil
import sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("lang_kit", os.path.join(ROOT, "tools", "lang-kit.py"))
kit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(kit)

POT = '''msgid ""
msgstr ""

#. Main menu tab
msgctxt "lang_options"
msgid "Options"
msgstr ""

#. Old comment
#. box: 1 px, font 1 px
#, max-length:1, max-size:1
msgctxt "lang_quit"
msgid "Quit"
msgstr ""

#. Event feed
msgctxt "lang_joined"
msgid "{blue}{player}{reset} joined the game"
msgstr ""

#. In-match menu button
msgctxt "lang_match_mainMenu"
msgid "Main Menu"
msgstr ""

#. Legacy, not shown
msgctxt "lang_mainMenu"
msgid "Main Menu"
msgstr ""

#. Hint, wrapped on screen
msgctxt "lang_hint"
msgid "Fire your primary weapon. Hold for automatic weapons."
msgstr ""
'''


def main():
    scratch = os.path.join(sys.argv[1], "lang-kit")
    shutil.rmtree(scratch, ignore_errors=True)  # an earlier run's pictures (ROBO-384)
    os.makedirs(scratch, exist_ok=True)
    pot = os.path.join(scratch, "en.pot")
    with open(pot, "w", encoding="utf-8", newline="\n") as f:
        f.write(POT)
    trace = os.path.join(scratch, "a.texts.tsv")
    with open(trace, "w", encoding="latin-1", newline="\n") as f:
        # upper-cased label in a 140 px box, 70 px wide; the same key in a wider box elsewhere; a colour byte;
        # a wrapped line; a text no key has; a text two keys have
        f.write("OPTIONS\t140\t70\t32\ttitle\nQuit\t0\t40\t32\ttitle\n\x01Bob\x08 joined the game\t0\t200\t23\tbody\n"
                "Hold for automatic weapons.\t0\t250\t23\tbody\n12:30\t0\t40\t23\tbody\nMAIN MENU\t180\t90\t32\ttitle\n")
    traces = {"a": kit.read_trace(trace), "b": [("Options", 300, 70, 32, "title")]}
    found = kit.collect(traces, kit.pot_texts(pot))
    failures = []
    expect = {"lang_options": ({"a", "b"}, (14, 140, 32, "title upper")), "lang_quit": ({"a"}, None),
              "lang_joined": ({"a"}, None), "lang_hint": ({"a"}, None),
              # two keys with the drawn text: both on the screen, neither gets the box
              "lang_match_mainMenu": ({"a"}, None), "lang_mainMenu": ({"a"}, None)}
    got = {k: (v["screens"], v["limit"]) for k, v in found.items()}
    if got != expect:
        failures.append(f"collect: {got}")
    out = kit.apply(POT, found)
    if "#. box: 140 px, font 32 px title upper\n#, max-length:14, max-size:140\nmsgctxt \"lang_options\"" not in out:
        failures.append("apply: no limit lines above lang_options")
    if "box: 1 px" in out or "max-length:1," in out or "#. Old comment\nmsgctxt \"lang_quit\"" not in out:
        failures.append("apply: kept the stale limit of lang_quit")
    if kit.apply(out, found) != out:
        failures.append("apply: not idempotent")
    tsv = kit.screens_tsv(found)
    if "lang_options\ta,b\n" not in tsv:
        failures.append(f"screens_tsv: {tsv}")
    # ROBO-321: --language runs the screens in a translation for the spot check (languageFile in each config)
    cfg = kit.screen_config('languageFile "x.po"\n', os.path.join(scratch, "pl.po"))
    want = os.path.abspath(os.path.join(scratch, "pl.po")).replace(os.sep, "/")  # forward slashes on Windows too
    if not cfg.endswith(f'languageFile "{want}"\n') or not cfg.startswith("r_showStats false\n"):
        failures.append(f"screen_config: {cfg!r}")
    if kit.main(["exe", scratch, "--language", "pl.po", "--write"]) != 2:
        failures.append("--write with --language must refuse: the limits come from English")
    if kit.main(["exe", scratch, "--write", "--language"]) != 2:
        failures.append("--language without a file must refuse, not shoot English with --write")
    # ROBO-340: --art-pack needs a pack folder and never goes with --write
    pack = os.path.join(scratch, "pack")
    os.makedirs(os.path.join(pack, "main"), exist_ok=True)
    for args, why in ((["exe", scratch, "--art-pack"], "without a folder"), (["exe", scratch, "--art-pack", ""], "empty"),
                      (["exe", scratch, "--art-pack", pack, "--write"], "with --write"),
                      (["exe", scratch, "--art-pack", os.path.join(scratch, "none")], "on a folder without main/pack.tsv"),
                      (["exe", scratch, "--art-pack", pack], "on a folder without main/pack.tsv")):
        if kit.main(args) != 2:
            failures.append(f"--art-pack {why} must refuse")
    # ROBO-340: a run that saved no picture is run once more (a covered macOS window can skip the frame)
    import autotest_client
    real, runs = autotest_client.run_client, []
    pref = os.path.join(scratch, "pref")

    def fake(exe, pref_dir, script, config, own_xvfb=False):
        runs.append(script)
        if len(runs) == 2:
            os.makedirs(os.path.join(pref_dir, "screenshots"), exist_ok=True)
            open(os.path.join(pref_dir, "screenshots", "s.bmp"), "w").close()
        return 0, "log"
    autotest_client.run_client = fake
    try:
        code, _, shot = kit.shoot("exe", pref, "s.txt", "", "s")
        if len(runs) != 2 or shot != os.path.join(pref, "screenshots", "s.bmp"):
            failures.append(f"shoot: {len(runs)} runs, picture {shot}")
        runs.clear()
        autotest_client.run_client = lambda *a, **k: (runs.append(1), (3, "crash"))[1]
        if kit.shoot("exe", os.path.join(scratch, "pref2"), "s.txt", "", "s")[2] is not None or len(runs) != 1:
            failures.append("shoot: a failed run must not be repeated or give a picture")
        # an accepted --art-pack reaches the client as BV2_DATA_DIR, stacked over the base pack (ADR 0069)
        seen = []
        autotest_client.run_client = lambda *a, **k: (seen.append(os.environ.get("BV2_DATA_DIR")), (3, "crash"))[1]
        old = os.environ.get("BV2_DATA_DIR")
        kit.run_screens("exe", os.path.join(scratch, "out"), None, pack)
        if seen[:1] != [os.path.abspath(pack)]:
            failures.append(f"run_screens: BV2_DATA_DIR {seen[:1]}, want {os.path.abspath(pack)}")
        if old is None:
            os.environ.pop("BV2_DATA_DIR", None)
        else:
            os.environ["BV2_DATA_DIR"] = old
    finally:
        autotest_client.run_client = real
    for f in failures:
        print("FAIL " + f)
    if not failures:
        print("ok: lang_kit")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
