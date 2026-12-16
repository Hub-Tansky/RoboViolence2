#!/usr/bin/env python3
"""Hard-coded text check (ROBO-021; run by tools/check-hygiene.py, CI `hygiene` job).

Player-visible text comes from content/languages/en.pot (lang::tr, lang::trn, lang::format; ADR ROBO-317). This
fails when game/src has a string literal that looks like text (a word of two letters or more, and a space or a
capital first letter; an all-caps word such as "RESUME" only as an argument of a drawing call on the same line,
ROBO-334) and is not in tools/lang-literals-allow.txt, the list of literals that are not player text: console and log
output, config names, protocol strings. Add a literal there only when players never see it.
Usage: tools/lang-literals.py [--list]   (--list prints every text-like literal per file and exits 0)
Python 3, stdlib only.
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ALLOW = os.path.join(ROOT, "tools", "lang-literals-allow.txt")
SKIP = ("tinyxml",)  # third-party parser messages, never shown to players
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"|\'(?:[^\'\\\n]|\\.)*\'')  # a string, or a char literal (skipped)
TEXT = re.compile(r"[A-Za-z]{2}")
NOT_TEXT = re.compile(r"\.(tga|png|wav|ogg|cfg|bvm|dko|db|txt|po|pot|ttf|lang|sql|log|bmp|exe)\b|^main/|^[a-z_]+$|^[a-z][A-Za-z0-9]*$")
ALL_CAPS = re.compile(r"^[A-Z][A-Z0-9_]+$")  # an id (env var, tag), unless a drawing call draws it
DRAW = re.compile(r"\b(?:(?:k|kit)::(?:text|textWidth|button|tab|field|chip)|print(?:Center|Left|Right)Text|dkfPrint)\(")


def drawn_spans(line):
    """[(start, end)] of the argument lists of the drawing calls on one line (to the line's end if unclosed)"""
    spans = []
    for m in DRAW.finditer(line):
        depth, i = 1, m.end()
        while i < len(line) and depth:
            if line[i] in "\"'":
                lit = LITERAL.match(line, i)
                i = lit.end() if lit else i + 1
                continue
            depth += {"(": 1, ")": -1}.get(line[i], 0)
            i += 1
        spans.append((m.end(), i))
    return spans


def strip_comments(text):
    """The source with comments blanked (strings kept), line breaks unchanged"""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            i = j + 1
        elif text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * text.count("\n", i, j))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def literals(path):
    """[(line, literal)] of the text-like literals in one source file"""
    with open(path, encoding="utf-8", errors="replace") as f:
        source = strip_comments(f.read())
    found = []
    for n, line in enumerate(source.split("\n"), 1):
        if line.lstrip().startswith("#"):
            continue  # #include, #pragma, #define names
        spans = drawn_spans(line)
        for m in LITERAL.finditer(line):
            t = m.group(1)
            if t is None or not TEXT.search(t) or not (" " in t or t[:1].isupper()) or NOT_TEXT.search(t):
                continue
            if ALL_CAPS.search(t) and not any(a <= m.start() < b for a, b in spans):
                continue
            found.append((n, t))
    return found


def sources():
    files = sorted(glob.glob(os.path.join(ROOT, "game", "src", "*.cpp")) + glob.glob(os.path.join(ROOT, "game", "src", "*.h")))
    return [p for p in files if not os.path.basename(p).startswith(SKIP)]


def read_allow():
    allowed = set()
    with open(ALLOW, encoding="utf-8") as f:
        for line in f:
            if line.strip() and not line.startswith("#"):
                path, _, text = line.rstrip("\n").partition("\t")
                allowed.add((path, text))
    return allowed


def main(args):
    if args[:1] == ["--list"]:
        for p in sources():
            for n, t in literals(p):
                print(f"{os.path.relpath(p, ROOT)}:{n}: {t}")
        return 0
    allowed, bad, seen = read_allow(), 0, set()
    for p in sources():
        rel = os.path.relpath(p, ROOT).replace(os.sep, "/")
        for n, t in literals(p):
            seen.add((rel, t))
            if (rel, t) not in allowed:
                print(f"{rel}:{n}: hard-coded text \"{t}\": move it to content/languages/en.pot and use lang::tr, "
                      "or, if players never see it, add it to tools/lang-literals-allow.txt")
                bad += 1
    for rel, t in sorted(allowed - seen):
        print(f"tools/lang-literals-allow.txt: {rel}\t{t} is no longer in the source: remove the line")
        bad += 1
    if bad:
        return 1
    print("ok: no hard-coded player text")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
