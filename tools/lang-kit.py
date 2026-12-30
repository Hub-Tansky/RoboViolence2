#!/usr/bin/env python3
"""Translation kit screens and limits (ROBO-318): runs the English screenshot goldens (tests/golden/*.txt, not
art-pack-*, pl-* or qps-*) and the extra kit screens (tests/lang-kit/*.txt) with the client's text trace on, then

- saves each frame as <out>/screens/<name>.png, the picture of that screen for a translator or model;
- writes content/languages/screens.tsv: key, then the screens that show it (the golden or kit script names);
- sets, in content/languages/en.pot, for each key drawn in a fixed box (button, tab, field, chip):
  `#. box: <B> px, font <S> px <face>[ upper]` (font id; upper: the label is drawn upper-cased) and `#, max-length:<N>, max-size:<B>`, N = the drawn length scaled by box / text width
  (1080p pixels, the narrowest box the key appears in).

Usage: tools/lang-kit.py <bv2 client> <out dir> [--write | --language <ll.po>] [--art-pack <dir>]
Without --write it only prints what it would change; --language <po> shoots the same screens in that translation, for the
native speaker's spot check (ROBO-321). --art-pack <dir> shoots them on that art pack (a folder holding main/pack.tsv, such
as build/<preset>/runtime/packs/robo_art), so the fonts are the ones players see; not with --write, whose limits come from
the base pack. A screen whose picture is missing is shot once more (a covered macOS window can skip the frame).
On macOS the client is build/<preset>/runtime/roboviolence.app/Contents/MacOS/roboviolence. Needs Xvfb on Linux, as the goldens do.
Python 3, stdlib only.
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tests"))
POT = os.path.join(ROOT, "content", "languages", "en.pot")
SCREENS = os.path.join(ROOT, "content", "languages", "screens.tsv")
TAG = re.compile(r"\{(blue|green|cyan|red|pink|orange|grey|reset|yellow)\}")
PLACEHOLDER = re.compile(r"\\\{\w+\\\}")
COLOUR_BYTES = re.compile("[\x01-\x09]")


def unescape(s):
    return s.replace('\\"', '"').replace("\\n", "\n").replace("\\\\", "\\")


def pot_texts(path):
    """{key: [English texts]} (msgid and msgid_plural, tags removed)"""
    texts, key = {}, None
    with open(path, encoding="utf-8") as f:
        for line in f:
            m = re.match(r'(msgctxt|msgid|msgid_plural) "(.*)"$', line.rstrip("\n"))
            if not m:
                continue
            if m[1] == "msgctxt":
                key = m[2]
            elif key:
                texts.setdefault(key, []).append(TAG.sub("", unescape(m[2])))
    return texts


def matchers(texts):
    """[(key, compiled pattern)]: a text with its {placeholders} as wildcards, case ignored (labels are upper-cased)"""
    out = []
    for key, variants in texts.items():
        for t in variants:
            if t.strip():
                pattern = PLACEHOLDER.sub(".+?", re.escape(t.replace("\n", " ")))
                out.append((key, re.compile(pattern, re.IGNORECASE | re.DOTALL)))
    return out


def read_trace(path):
    """[(text, box, width, size, face)] of a .texts.tsv (1080p pixels; box 0 = no box; face a font id)"""
    rows = []
    with open(path, encoding="latin-1") as f:  # font bytes, one per letter
        for line in f:
            parts = line.rstrip("\n").split("\t")
            if len(parts) == 5:
                rows.append((COLOUR_BYTES.sub("", parts[0]), int(parts[1]), int(parts[2]), int(parts[3]), parts[4]))
    return rows


def collect(traces, texts):
    """{key: {"screens": set, "limit": (max-length, box, size, face) or None}} from {screen: trace rows}"""
    found, pats = {}, matchers(texts)
    for screen, rows in traces.items():
        for text, box, width, size, face in rows:
            hits = [key for key, pat in pats if pat.fullmatch(text)]
            if not hits and len(text) >= 12:  # one line of a wrapped text: no box, the screen only
                hits = [key for key, variants in texts.items() if any(text.lower() in v.lower() for v in variants)]
                box = 0
            hits = list(dict.fromkeys(hits))
            for key in hits:
                entry = found.setdefault(key, {"screens": set(), "limit": None})
                entry["screens"].add(screen)
                if box and width and len(hits) == 1:  # two keys with this text: which one has the box is unknown
                    n = max(1, int(len(text) * box / width))  # the drawn text (placeholders filled) fills width
                    if entry["limit"] is None or box < entry["limit"][1]:
                        upper = text.isupper() and not any(v.isupper() for v in texts[key])  # drawn upper-cased
                        entry["limit"] = (n, box, size, face + (" upper" if upper else ""))
    return found


def apply(pot_text, found):
    """en.pot with each boxed key's `#. box:` and `#, max-length` lines set (old ones replaced)"""
    out, block = [], []
    for line in pot_text.split("\n") + [""]:
        if line.startswith("#. box:") or line.startswith("#, max-length:"):
            continue
        block.append(line)
        m = re.match(r'msgctxt "(.*)"$', line)
        if m and found.get(m[1], {}).get("limit"):
            n, box, size, face = found[m[1]]["limit"]
            block[-1:-1] = [f"#. box: {box} px, font {size} px {face}", f"#, max-length:{n}, max-size:{box}"]
        if not line:
            out += block
            block = []
    return "\n".join(out[:-1]) if out and out[-1] == "" else "\n".join(out)


def screens_tsv(found):
    lines = ["# key\tscreens showing it (tests/golden/<name>.png or tests/lang-kit/<name>.txt); tools/lang-kit.py writes it"]
    for key in sorted(found):
        lines.append(key + "\t" + ",".join(sorted(found[key]["screens"])))
    return "\n".join(lines) + "\n"


def scripts():
    names = [p for p in sorted(glob.glob(os.path.join(ROOT, "tests", "golden", "*.txt")))
             if not os.path.basename(p).startswith(("art-pack-", "pl-", "qps-"))]
    return names + sorted(glob.glob(os.path.join(ROOT, "tests", "lang-kit", "*.txt")))


def screen_config(extra, language=None):
    """The client config of one screen: no stats overlay, the script's own .cfg lines, then the translation, if any"""
    return "r_showStats false\n" + extra + (f'languageFile "{os.path.abspath(language).replace(os.sep, "/")}"\n' if language else "")


def shoot(exe, pref, script, config, name):
    """(exit code, log, screenshot path or None) of one screen, run twice when the first run saved no picture"""
    from autotest_client import run_client
    shot = os.path.join(pref, "screenshots", name + ".png")
    for _ in range(2):
        code, log = run_client(exe, pref, script, config, own_xvfb=True)
        if code != 0:
            break
        if os.path.exists(shot):
            return code, log, shot
    return code, log, None


def run_screens(exe, out, language=None, art_pack=None):
    from screenshots import read_png, write_png
    if art_pack:  # stacked over the base pack, as the art-pack-* goldens do (ADR 0069)
        os.environ["BV2_DATA_DIR"] = os.path.abspath(art_pack)
    traces = {}
    os.makedirs(os.path.join(out, "screens"), exist_ok=True)
    for script in scripts():
        name = os.path.basename(script)[:-4]
        config = script[:-4] + ".cfg"
        extra = open(config).read() if os.path.exists(config) else ""
        pref = os.path.join(out, "pref", name)
        code, log, shot = shoot(exe, pref, script, screen_config(extra, language), name)
        if shot is None:
            print(log[-2000:])
            print(f"FAIL: {name}: exit code {code}")
            return None
        write_png(os.path.join(out, "screens", name + ".png"), *read_png(shot))
        traces[name] = read_trace(shot[:-4] + ".texts.tsv")
    return traces


def option(args, name):
    """(value or None, args without the option, given without a value or with an empty one)"""
    if name not in args:
        return None, args, False
    i = args.index(name)
    value = args[i + 1] if i + 1 < len(args) and not args[i + 1].startswith("--") else None
    return value, args[:i] + args[i + 2 if value is not None else i + 1:], not value


def main(args):
    language, args, bad_language = option(args, "--language")
    art_pack, args, bad_pack = option(args, "--art-pack")
    if (len(args) < 2 or args[0].startswith("--") or args[1].startswith("--") or bad_language or bad_pack
            or ((language or art_pack) and "--write" in args)):
        print(__doc__)
        return 2
    if art_pack and not os.path.isfile(os.path.join(art_pack, "main", "pack.tsv")):
        print(f"no art pack in {art_pack}: it needs main/pack.tsv (build/<preset>/runtime/packs/robo_art)")
        return 2
    traces = run_screens(args[0], os.path.abspath(args[1]), language, art_pack)
    if traces is None:
        return 1
    if language:
        print(f"{len(traces)} screens in {language}: {os.path.join(os.path.abspath(args[1]), 'screens')}")
        return 0
    found = collect(traces, pot_texts(POT))
    pot = open(POT, encoding="utf-8").read()
    new_pot, tsv = apply(pot, found), screens_tsv(found)
    boxed = sum(1 for e in found.values() if e["limit"])
    print(f"{len(traces)} screens, {len(found)} keys seen, {boxed} in a fixed box")
    if "--write" in args:
        with open(POT, "w", encoding="utf-8", newline="\n") as f:
            f.write(new_pot)
        with open(SCREENS, "w", encoding="utf-8", newline="\n") as f:
            f.write(tsv)
        print("wrote content/languages/en.pot and screens.tsv")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
