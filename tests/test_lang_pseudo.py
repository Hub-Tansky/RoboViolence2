#!/usr/bin/env python3
"""ROBO-319: tools/lang-pseudo.py keeps placeholders, tags and escapes, uses only font letters, makes texts about 40 %
longer in brackets, and tests/data/qps.po is up to date and valid (tools/lang-check.py).

Usage: test_lang_pseudo.py <scratch dir>
"""
import importlib.util
import os
import shutil
import subprocess
import sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, os.path.join(ROOT, "tools", path))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main():
    pseudo, check = load("lang_pseudo", "lang-pseudo.py"), load("lang_check", "lang-check.py")
    failures = []
    text = "{blue}{player}{reset} took the flag\\n\\\"Go\\\""
    out = pseudo.pseudo(text)
    if not (out.startswith("[") and out.endswith("]")):
        failures.append(f"no brackets: {out}")
    for kept in ("{blue}", "{player}", "{reset}", "\\n", "\\\""):
        if out.count(kept) != text.count(kept):
            failures.append(f"changed {kept}: {out}")
    if "ö" not in out or "é" not in out:
        failures.append(f"no accented letters: {out}")
    odd = {c for c in out if ord(c) > 127 and c not in check.FONT_LETTERS}
    if odd:
        failures.append(f"letters the font lacks: {odd}")
    plain = "Options menu"  # 12 letters -> 17 with brackets and padding
    if not 16 <= len(pseudo.pseudo(plain)) <= 18:
        failures.append(f"not ~40 % longer: {pseudo.pseudo(plain)}")
    if pseudo.pseudo("") != "":
        failures.append("the empty text changed")
    r = subprocess.run([sys.executable, "-B", os.path.join(ROOT, "tools", "lang-pseudo.py"), "--check"],
                       capture_output=True, encoding="utf-8")
    if r.returncode != 0:
        failures.append(r.stdout.strip())
    lang_dir = os.path.join(sys.argv[1], "lang-pseudo")
    shutil.rmtree(lang_dir, ignore_errors=True)
    os.makedirs(lang_dir)
    shutil.copy(os.path.join(ROOT, "content", "languages", "en.pot"), lang_dir)
    shutil.copy(os.path.join(ROOT, "tests", "data", "qps.po"), lang_dir)
    r = subprocess.run([sys.executable, "-B", os.path.join(ROOT, "tools", "lang-check.py"), lang_dir],
                       capture_output=True, encoding="utf-8")
    if r.returncode != 0 or "qps.po" in r.stdout:  # no problems and no untranslated keys
        failures.append("lang-check on qps.po:\n" + r.stdout)
    for f in failures:
        print("FAIL " + f)
    if not failures:
        print("ok: lang_pseudo")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
