#!/usr/bin/env python3
"""Translation checks (run by tools/check-hygiene.py, CI `hygiene` job; ADR 0011, ADR ROBO-317).

en.pot is the English source. Fails when en.pot or a content/languages/*.po file is not valid PO as the game parses it
(game/src/Lang.cpp), an en.pot key has no "#." context comment, a .po has a key en.pot doesn't have, changes a text's set of {placeholders}, changes its colour
tags ({red}, {reset}, ...), or has plural forms that don't match its Plural-Forms header. Warns about
characters the font lacks; reports untranslated keys per language. Skips "#, fuzzy" entries (the game shows English) and
fails a machine translation (X-Machine-Translation header) without an X-Spot-Check header (ROBO-321) or the owner's
recorded acceptance, X-Owner-Acceptance (ROBO-356).
Also checks packaging/l10n: installer.pot, store.pot and <ll>/*.po the same way, plus max-length and Inno Setup codes.
Usage: tools/lang-check.py [languages dir [packaging l10n dir]]   (default content/languages, packaging/l10n)
Python 3, stdlib only.
"""
import glob
import os
import re
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANG_DIR = os.path.join(ROOT, "content", "languages")
L10N_DIR = os.path.join(ROOT, "packaging", "l10n")  # installer and store texts (ADR ROBO-320)
sys.dont_write_bytecode = True  # no tools/__pycache__ in the checkout (review.sh scope)
sys.stdout.reconfigure(encoding="utf-8")  # warnings quote non-ASCII text; Windows consoles default to cp1252

ESCAPES = re.compile(r'\\[n"\\]')
QUOTED = re.compile(r'"((?:[^"\\]|\\.)*)"$')
KEYWORDS = re.compile(r"msgctxt|msgid|msgid_plural|msgstr|msgstr\[(\d+)\]$")
# The font's colour bytes 1-9 as tags (game/src/Lang.cpp TAGS)
TAGS = ("blue", "green", "cyan", "red", "pink", "orange", "grey", "reset", "yellow")
LANGUAGE_CODE = re.compile(r"[a-z]{2,3}(_[A-Z]{2})?")  # a packaging/l10n folder name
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
    msgstr[0..]), comments (the "#." lines) and flags (the "#," ones); raises ValueError where the game's parser would fail."""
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
                if "msgstr" in cur:  # a comment after a msgstr starts the next entry
                    flush()
                    cur, field = {}, None
                if line.startswith("#."):
                    cur.setdefault("comments", []).append(line[2:].strip())
                elif line.startswith("#,"):
                    cur.setdefault("flags", []).extend(f.strip() for f in line[2:].split(","))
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


def check_text(name, key, text, english, allowed, font=True):
    """Problems of one translated text against its English: placeholders and colour tags; with font, a warning about
    letters the game's font lacks."""
    bad = 0
    unknown = placeholders(text) - allowed
    if unknown:
        print(f"{name}: {key} uses placeholders {sorted(unknown)} the English lacks")
        bad += 1
    if tags(text) != tags(english):
        print(f"{name}: {key} changes the colour tags {dict(tags(english))} to {dict(tags(text))}")
        bad += 1
    odd = sorted({c for c in text if font and ord(c) > 127 and c not in FONT_LETTERS})
    if odd:
        print(f"{name}: warning: {key} uses {''.join(odd)}, which the font lacks: the OS default skips this file")
    return bad


def max_length(entry):
    """The N of a "#, max-length:N" flag, or None"""
    for flag in entry.get("flags", []):
        if flag.startswith("max-length:"):
            return int(flag.split(":", 1)[1])
    return None


def packaging_problem(source, key, text, limit):
    """Why a packaging text (packaging/l10n, ADR ROBO-320) can't ship, or None: over its max-length (enforced here,
    unlike the game's, which only guide), or braces, %, backslashes or line breaks in an installer text"""
    if limit is not None and len(unescape(text)) > limit:
        return f"{key} has {len(unescape(text))} characters, max-length {limit}"
    if source == "installer.pot" and re.search(r"[{}%\\]", text):
        return f"{key} has {{, }}, %, a backslash or a line break, which Inno Setup and .desktop files read as codes"
    return None


def unescape(text):
    return ESCAPES.sub(lambda m: {"\\n": "\n", '\\"': '"', "\\\\": "\\"}[m.group(0)], text)


def check_po(name, entries, english, source="en.pot"):
    """Prints the problems of one translation of source; returns how many fail the check. A source other than en.pot
    is a packaging catalog: no font warning, max-length enforced."""
    bad, done = 0, set()
    if header_value(entries, "X-Machine-Translation") and not (header_value(entries, "X-Spot-Check")
                                                               or header_value(entries, "X-Owner-Acceptance")):
        print(f"{name}: machine translation without an X-Spot-Check header: a native speaker checks it, or the owner "
              "accepts it (X-Owner-Acceptance), before it ships (content/languages/README.md, ROBO-321, ROBO-356)")
        bad += 1
    rule = header_value(entries, "Plural-Forms")
    nplurals = int(re.search(r"nplurals\s*=\s*(\d+)", rule)[1]) if rule and "nplurals" in rule else 2
    for e in entries:
        key = e.get("msgctxt")
        if not key or not any(e.get("msgstr", [])) or "fuzzy" in e.get("flags", []):
            continue  # untranslated, or fuzzy: the game shows English (ROBO-321)
        if key not in english:
            print(f"{name}: unknown key {key}")
            bad += 1
            continue
        en = english[key]
        if ("msgid_plural" in en) != ("msgid_plural" in e):
            print(f"{name}: {key} must {'' if 'msgid_plural' in en else 'not '}have plural forms, as {source}")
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
            bad += check_text(name, key, text, en["msgid"], allowed, source == "en.pot")
            problem = source != "en.pot" and packaging_problem(source, key, text, max_length(en))
            if problem:
                print(f"{name}: {problem}")
                bad += 1
            if placeholders(text) != allowed:
                print(f"{name}: {key} drops placeholders {sorted(allowed - placeholders(text))}")
                bad += 1
        done.add(key)
    missing = [k for k in english if k not in done]
    if missing:
        print(f"{name}: {len(missing)} of {len(english)} keys untranslated (English shown): {', '.join(missing[:5])}"
              + (", ..." if len(missing) > 5 else ""))
    return bad


def read_english(lang_dir, source="en.pot"):
    """{key: entry} of en.pot (or another source catalog in lang_dir); raises ValueError for invalid PO, a repeated key
    or a key without a "#." context comment (a "#. box:" line from tools/lang-kit.py doesn't count)."""
    english = {}
    for e in read_po(os.path.join(lang_dir, source)):
        key = e.get("msgctxt")
        if not key:
            continue
        if key in english:
            raise ValueError(f"{source}: {key} twice")
        if not [c for c in e.get("comments", []) if c and not c.startswith("box:")]:
            raise ValueError(f"{source}: {key} has no context comment (#. where and how it is shown, ROBO-318)")
        if source != "en.pot" and packaging_problem(source, key, e["msgid"], max_length(e)):
            raise ValueError(f"{source}: {packaging_problem(source, key, e['msgid'], max_length(e))}")
        english[key] = e
    return english


def check_packaging(l10n_dir):
    """installer.pot and store.pot (ADR ROBO-320) and their translations <ll>/installer.po, <ll>/store.po; returns
    how many problems fail the check"""
    bad = 0
    for source in ("installer.pot", "store.pot"):
        try:
            english = read_english(l10n_dir, source)
        except ValueError as e:
            print(e)
            bad += 1
            continue
        for path in sorted(glob.glob(os.path.join(l10n_dir, "*", source[:-4] + ".po"))):
            name = os.path.relpath(path, l10n_dir).replace(os.sep, "/")
            if not LANGUAGE_CODE.fullmatch(os.path.basename(os.path.dirname(path))):
                print(f"{name}: the folder must be a language code, ll or ll_CC")
                bad += 1
                continue
            try:
                bad += check_po(name, read_po(path), english, source)
            except ValueError as e:
                print(e)
                bad += 1
    return bad


def main(lang_dir=LANG_DIR, l10n_dir=L10N_DIR):
    bad = check_packaging(l10n_dir)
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
    sys.exit(main(*sys.argv[1:3]))
