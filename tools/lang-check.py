#!/usr/bin/env python3
"""Translation checks (run by tools/check-hygiene.py, CI `hygiene` job; ADR 0011, ADR ROBO-317).

en.pot is the English source. Fails when en.pot or a content/languages/*.po file is not valid PO as the game parses it
(game/src/Lang.cpp), an en.pot key has no "#." context comment, a .po has a key en.pot doesn't have, changes a text's set of {placeholders}, changes its colour
tags ({red}, {reset}, ...), or has plural forms that don't match its Plural-Forms header. Warns about
characters the font lacks; reports untranslated keys per language.
Usage: tools/lang-check.py [languages dir]   (default content/languages)
Python 3, stdlib only.
"""
import glob
import os
import re
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANG_DIR = os.path.join(ROOT, "content", "languages")
sys.dont_write_bytecode = True  # no tools/__pycache__ in the checkout (review.sh scope)
sys.stdout.reconfigure(encoding="utf-8")  # warnings quote non-ASCII text; Windows consoles default to cp1252

ESCAPES = re.compile(r'\\[n"\\]')
QUOTED = re.compile(r'"((?:[^"\\]|\\.)*)"$')
KEYWORDS = re.compile(r"msgctxt|msgid|msgid_plural|msgstr|msgstr\[(\d+)\]$")
# The font's colour bytes 1-9 as tags (game/src/Lang.cpp TAGS)
TAGS = ("blue", "green", "cyan", "red", "pink", "orange", "grey", "reset", "yellow")
BRACED = re.compile(r"\{([A-Za-z0-9_]+)\}")


def font_letters():
    """The font's letters beyond ASCII: FONT_LATIN1 and FONT_EXTRA in engine/zeven/include/FontCodes.h (ADR 0067),
    plus Romanian's comma-below letters, which fontByteFor draws as the cedilla ones."""
    with open(os.path.join(ROOT, "engine", "zeven", "include", "FontCodes.h"), encoding="utf-8") as f:
        text = f.read()
    latin1 = re.search(r"FONT_LATIN1\[32\] = \{([^}]*)\}", text)[1]
    letters = {chr(int(n)) for n in re.findall(r"\d+", latin1)}
    letters |= {chr(int(h, 16)) for h in re.findall(r"\{0x([0-9A-Fa-f]+), '", text)}
    if len(letters) != 128:
        raise SystemExit(f"lang-check: read {len(letters)} letters from FontCodes.h, expected 128")
    return letters | set("ȘșȚț")


FONT_LETTERS = font_letters()


def placeholders(text):
    return {n for n in BRACED.findall(text) if n not in TAGS}


def tags(text):
    return Counter(n for n in BRACED.findall(text) if n in TAGS)


def read_po(path):
    """[entry] of a PO file, each a dict with msgctxt, msgid, msgid_plural (optional), msgstr (a list: one string, or
    msgstr[0..]) and comments (the "#." lines); raises ValueError where the game's parser would fail."""
    entries, cur, field = [], {}, None

    def flush():
        if cur:
            entries.append(cur)

    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.rstrip("\r\n").lstrip(" \t")
            if not line:
                continue
            if line.startswith("#"):
                if line.startswith("#.") and "msgstr" in cur:
                    flush()
                    cur, field = {}, None
                if line.startswith("#."):
                    cur.setdefault("comments", []).append(line[2:].strip())
                continue
            keyword, _, rest = line.partition(" ")
            if line.startswith('"'):
                keyword, rest = None, line
            else:
                m = KEYWORDS.fullmatch(keyword)
                if not m:
                    raise ValueError(f"{path}:{n}: unknown keyword {keyword!r}")
                if keyword in ("msgctxt", "msgid") and "msgstr" in cur:
                    flush()
                    cur = {}
                if keyword in cur or (keyword == "msgid_plural" and ("msgid" not in cur or "msgstr" in cur)):
                    raise ValueError(f"{path}:{n}: {keyword} twice or out of place")
                if keyword.startswith("msgstr"):
                    want = f"msgstr[{len(cur.get('msgstr', []))}]" if "msgid_plural" in cur else "msgstr"
                    if keyword != want or ("msgid_plural" not in cur and "msgstr" in cur):
                        raise ValueError(f"{path}:{n}: {keyword} out of order")
                    cur.setdefault("msgstr", []).append("")
                    field = ("msgstr", len(cur["msgstr"]) - 1)
                else:
                    cur[keyword] = ""
                    field = (keyword, None)
            q = QUOTED.match(rest)
            if not q or field is None or ESCAPES.sub("", q.group(1)).count("\\") or re.search(r"[\x00-\x1f]", q.group(1)):
                raise ValueError(f"{path}:{n}: bad string")
            if field[1] is None:
                cur[field[0]] += q.group(1)
            else:
                cur["msgstr"][field[1]] += q.group(1)
    flush()
    return entries


def header_value(entries, name):
    for e in entries:
        if "msgctxt" not in e and e.get("msgid") == "":
            m = re.search(re.escape(name) + r":\s*([^\\]*)", e["msgstr"][0])
            return m[1].strip() if m else None
    return None


def check_text(name, key, text, english, allowed):
    """Problems of one translated text against its English: placeholders and colour tags."""
    bad = 0
    unknown = placeholders(text) - allowed
    if unknown:
        print(f"{name}: {key} uses placeholders {sorted(unknown)} the English lacks")
        bad += 1
    if tags(text) != tags(english):
        print(f"{name}: {key} changes the colour tags {dict(tags(english))} to {dict(tags(text))}")
        bad += 1
    odd = sorted({c for c in text if ord(c) > 127 and c not in FONT_LETTERS})
    if odd:
        print(f"{name}: warning: {key} uses {''.join(odd)}, which the font lacks: the OS default skips this file")
    return bad


def check_po(name, entries, english):
    """Prints the problems of one translation; returns how many fail the check."""
    bad, done = 0, set()
    rule = header_value(entries, "Plural-Forms")
    nplurals = int(re.search(r"nplurals\s*=\s*(\d+)", rule)[1]) if rule and "nplurals" in rule else 2
    for e in entries:
        key = e.get("msgctxt")
        if not key or not any(e.get("msgstr", [])):
            continue
        if key not in english:
            print(f"{name}: unknown key {key}")
            bad += 1
            continue
        en = english[key]
        if ("msgid_plural" in en) != ("msgid_plural" in e):
            print(f"{name}: {key} must {'' if 'msgid_plural' in en else 'not '}have plural forms, as en.pot")
            bad += 1
            continue
        if "msgid_plural" in en:
            if len(e["msgstr"]) != nplurals:
                print(f"{name}: {key} has {len(e['msgstr'])} plural forms, Plural-Forms says {nplurals}")
                bad += 1
            allowed = placeholders(en["msgid"] + en["msgid_plural"])
            for text in e["msgstr"]:
                bad += check_text(name, key, text, en["msgid"], allowed) if text else 0
        else:
            text, allowed = e["msgstr"][0], placeholders(en["msgid"])
            bad += check_text(name, key, text, en["msgid"], allowed)
            if placeholders(text) != allowed:
                print(f"{name}: {key} drops placeholders {sorted(allowed - placeholders(text))}")
                bad += 1
        done.add(key)
    missing = [k for k in english if k not in done]
    if missing:
        print(f"{name}: {len(missing)} of {len(english)} keys untranslated (English shown): {', '.join(missing[:5])}"
              + (", ..." if len(missing) > 5 else ""))
    return bad


def read_english(lang_dir):
    """{key: entry} of en.pot; raises ValueError for invalid PO, a repeated key or a key without a "#." context comment
    (a "#. box:" line from tools/lang-kit.py doesn't count)."""
    english = {}
    for e in read_po(os.path.join(lang_dir, "en.pot")):
        key = e.get("msgctxt")
        if not key:
            continue
        if key in english:
            raise ValueError(f"en.pot: {key} twice")
        if not [c for c in e.get("comments", []) if c and not c.startswith("box:")]:
            raise ValueError(f"en.pot: {key} has no context comment (#. where and how it is shown, ROBO-318)")
        english[key] = e
    return english


def main(lang_dir=LANG_DIR):
    bad = 0
    try:
        english = read_english(lang_dir)
    except ValueError as e:
        print(e)
        return 1
    for path in sorted(glob.glob(os.path.join(lang_dir, "*.po"))):
        try:
            bad += check_po(os.path.basename(path), read_po(path), english)
        except ValueError as e:
            print(e)
            bad += 1
    if bad:
        return 1
    print("ok: translations")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:2]))
