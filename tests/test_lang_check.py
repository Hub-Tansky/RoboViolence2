#!/usr/bin/env python3
"""Phase B step 13, ROBO-317, ROBO-318: tools/lang-check.py fails on bad translations and passes good ones.

Usage: test_lang_check.py <scratch dir>
"""
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECK = os.path.join(ROOT, "tools", "lang-check.py")
ENTRY = 'msgctxt "{key}"\nmsgid "x"\nmsgstr "{text}"\n'
PL_HEADER = 'msgid ""\nmsgstr "Plural-Forms: nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<12 || n%100>14) ? 1 : 2);\\n"\n\n'
MT_HEADER = 'msgid ""\nmsgstr ""\n"X-Machine-Translation: claude-opus-5-5, 2026-12-11\\n"\n\n'
PLURAL = 'msgctxt "lang_autobalanceIn"\nmsgid "x"\nmsgid_plural "y"\n'

# (case, .po content, should fail, text the output must contain)
CASES = [
    ("good", ENTRY.format(key="lang_joinedTheGame", text="{player}{reset} dolaczyl"), False, "ok: translations"),
    ("reordered", ENTRY.format(key="lang_playerChangedHisNameFor", text="{newName} (wcześniej {oldName}{reset})"), False,
     "ok: translations"),
    ("renamed placeholder", ENTRY.format(key="lang_joinedTheGame", text="{gracz}{reset} dolaczyl"), True,
     "uses placeholders ['gracz']"),
    ("dropped placeholder", ENTRY.format(key="lang_joinedTheGame", text="Ktos{reset} dolaczyl"), True,
     "drops placeholders ['player']"),
    ("dropped tag", ENTRY.format(key="lang_joinedTheGame", text="{player} dolaczyl"), True, "changes the colour tags"),
    ("unknown key", ENTRY.format(key="lang_nope", text="x"), True, "unknown key lang_nope"),
    ("repeated keyword", ENTRY.format(key="lang_quit", text="a") + 'msgstr "b"\n', True, "twice or out of place"),
    ("tab escape", ENTRY.format(key="lang_quit", text="a\\tb"), True, "bad string"),
    ("colour escape", ENTRY.format(key="lang_quit", text="a\\x4b"), True, "bad string"),
    ("raw tab", ENTRY.format(key="lang_quit", text="a\tb"), True, "bad string"),
    ("raw colour byte", ENTRY.format(key="lang_quit", text="a\x02b"), True, "bad string"),
    ("glyph", ENTRY.format(key="lang_quit", text="Выход"), False, "which the font lacks"),
    ("plural", PL_HEADER + PLURAL + 'msgstr[0] "za {n} sekunde"\nmsgstr[1] "za {n} sekundy"\nmsgstr[2] "za {n} sekund"\n',
     False, "ok: translations"),
    ("plural form count", PL_HEADER + PLURAL + 'msgstr[0] "a"\nmsgstr[1] "b"\n', True, "Plural-Forms says 3"),
    ("plural placeholder", PL_HEADER + PLURAL + 'msgstr[0] "{x}"\nmsgstr[1] "b"\nmsgstr[2] "c"\n', True,
     "uses placeholders ['x']"),
    ("plural missing", ENTRY.format(key="lang_autobalanceIn", text="x"), True, "must have plural forms"),
    # ROBO-321: a fuzzy entry is not checked (the game shows English), also with the flag after the previous msgstr
    ("fuzzy", "#, max-length:9, fuzzy\n" + ENTRY.format(key="lang_joinedTheGame", text="{gracz}"), False,
     "ok: translations"),
    ("fuzzy after msgstr", ENTRY.format(key="lang_quit", text="Wyjdz") + "#, fuzzy\n"
     + ENTRY.format(key="lang_joinedTheGame", text="{gracz}"), False, "ok: translations"),
    ("flag of the next entry", ENTRY.format(key="lang_quit", text="Wyjdz") + "#, max-length:3\n"
     + ENTRY.format(key="lang_joinedTheGame", text="{gracz}"), True, "uses placeholders ['gracz']"),
    # ROBO-321: machine translation (tools/lang-translate.py) ships only after a native speaker's spot check
    ("machine translation", MT_HEADER + ENTRY.format(key="lang_quit", text="Wyjdz"), True,
     "machine translation without an X-Spot-Check header"),
    ("spot-checked", MT_HEADER.replace("\\n\"\n\n", "\\n\"\n\"X-Spot-Check: Ann, 2026-12-11\\n\"\n\n")
     + ENTRY.format(key="lang_quit", text="Wyjdz"), False, "ok: translations"),
    # ROBO-356: or after the owner's recorded acceptance
    ("owner-accepted", MT_HEADER.replace("\\n\"\n\n", "\\n\"\n\"X-Owner-Acceptance: Piotr, 2026-12-17\\n\"\n\n")
     + ENTRY.format(key="lang_quit", text="Wyjdz"), False, "ok: translations"),
]


def main():
    lang_dir = os.path.join(sys.argv[1], "lang-check")
    shutil.rmtree(lang_dir, ignore_errors=True)
    os.makedirs(lang_dir)
    shutil.copy(os.path.join(ROOT, "content", "languages", "en.pot"), lang_dir)
    failures = 0
    for case, po, should_fail, expect in CASES:
        with open(os.path.join(lang_dir, "pl.po"), "w", encoding="utf-8", newline="\n") as f:
            f.write(po)
        r = subprocess.run([sys.executable, CHECK, lang_dir], capture_output=True, encoding="utf-8")
        if (r.returncode != 0) != should_fail or expect not in r.stdout:
            print(f"FAIL {case}: exit {r.returncode}\n{r.stdout}")
            failures += 1
    # ROBO-238: Polish letters have font bytes (engine/zeven/include/FontCodes.h), so no glyph warning
    with open(os.path.join(lang_dir, "pl.po"), "w", encoding="utf-8", newline="\n") as f:
        f.write(ENTRY.format(key="lang_quit", text="Wyjdź, Ș"))
    r = subprocess.run([sys.executable, CHECK, lang_dir], capture_output=True, encoding="utf-8")
    if r.returncode != 0 or "which the font lacks" in r.stdout:
        print(f"FAIL polish: exit {r.returncode}\n{r.stdout}")
        failures += 1
    # ROBO-021: the screenshot goldens' test Polish passes the check
    shutil.copy(os.path.join(ROOT, "tests", "data", "pl.po"), lang_dir)
    r = subprocess.run([sys.executable, CHECK, lang_dir], capture_output=True, encoding="utf-8")
    if r.returncode != 0 or "ok: translations" not in r.stdout:
        print(f"FAIL tests/data/pl.po: exit {r.returncode}\n{r.stdout}")
        failures += 1
    with open(os.path.join(lang_dir, "en.pot"), "a", encoding="utf-8") as f:
        f.write('\nmsgctxt "lang_quit"\nmsgid "again"\nmsgstr ""\n')
    os.remove(os.path.join(lang_dir, "pl.po"))
    r = subprocess.run([sys.executable, CHECK, lang_dir], capture_output=True, encoding="utf-8")
    if r.returncode == 0 or "lang_quit twice" not in r.stdout:
        print(f"FAIL repeated key in en.pot: exit {r.returncode}\n{r.stdout}")
        failures += 1
    # ROBO-318: every key needs a "#." context comment; a "#. box:" line from tools/lang-kit.py is not one
    shutil.copy(os.path.join(ROOT, "content", "languages", "en.pot"), lang_dir)
    with open(os.path.join(lang_dir, "en.pot"), "a", encoding="utf-8") as f:
        f.write('\n#. box: 100 px, font 32 px\nmsgctxt "lang_kit_bare"\nmsgid "x"\nmsgstr ""\n')
    r = subprocess.run([sys.executable, CHECK, lang_dir], capture_output=True, encoding="utf-8")
    if r.returncode == 0 or "lang_kit_bare has no context comment" not in r.stdout:
        print(f"FAIL key without a comment: exit {r.returncode}\n{r.stdout}")
        failures += 1
    if not failures:
        print("ok: lang_check")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
