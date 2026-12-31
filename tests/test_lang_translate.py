#!/usr/bin/env python3
"""ROBO-321: tools/lang-translate.py with a fake model (no API call, nothing billed). It merges with msgmerge and sends
only new or changed strings, one batch per screen with the style guide, glossary rows, screenshot and limits; checks
each answer, sends failures back at most twice, keeps what still fails and what the back-translation flags as
"#, fuzzy", writes the report, and its request carries the one config line and no key.

Usage: test_lang_translate.py <scratch dir>   (exit 77, skipped, without gettext's msgmerge)
"""
import contextlib
import importlib.util
import io
import json
import os
import re
import shutil
import sys

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANG = os.path.join(ROOT, "content", "languages")


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, os.path.join(ROOT, "tools", path))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def sent(request):
    """The entries of a request: the JSON after its "Entries:" line"""
    return json.loads(request["messages"][0]["content"][-1]["text"].split("\nEntries:\n", 1)[1])


def flip(text):
    """The fake translation: the case of each letter outside {placeholders} swapped, so the length stays"""
    return re.sub(r"\{\w+\}|[^{]+", lambda m: m[0] if m[0].startswith("{") else m[0].swapcase(), text)


class FakeModel:
    """Answers translation requests with the English flipped (plural forms: the English plural), review requests with
    a back-translation; lang_quit always loses its placeholder-free text to a bogus placeholder, lang_shotgun does so
    only on the first try, and the review flags lang_bazooka"""

    def __init__(self):
        self.calls = []

    def __call__(self, request):
        self.calls.append(request)
        entries = sent(request)
        if "reviews" in request["output_config"]["format"]["schema"]["properties"]:
            return {"reviews": [{"key": e["key"], "back_translation": flip(e["translation"][0]),
                                 "drift": e["key"] == "lang_bazooka", "note": "means rocket, tone fine"}
                                for e in entries if e["key"] != getattr(self, "unreviewed", None)]}
        out = []
        for e in entries:
            forms = [flip(e["english"])] if "forms" not in e else [flip(e["english_plural"])] * e["forms"]
            if (e["key"] == "lang_quit" and not getattr(self, "quit_ok", False)) or (
                    e["key"] == "lang_shotgun" and not e.get("rejected")):
                forms = ["{bogus} " + forms[0]]
            if e["key"] == getattr(self, "bad", None):
                forms = ["100 % " + forms[0]]
            if e["key"] == "lang_shotgun" and e.get("rejected") and len(e["rejected"]) == 1 and getattr(self, "tab", False):
                forms = ["a\tb"]  # a raw control character would make the whole file unreadable
            out.append({"key": e["key"], "forms": forms})
        return {"translations": out}


CLAUDE_STUB = r'''import json, os, re, sys
args = sys.argv[1:]
prompt = sys.stdin.read()
system = open(args[args.index("--system-prompt-file") + 1], encoding="utf-8").read()
image = "screen.png" in prompt
with open(CALLS, "a", encoding="utf-8") as f:
    f.write(json.dumps({"argv": args, "system": system, "image": image, "files": sorted(os.listdir("."))}) + "\n")
if "Screen: " in prompt and '"lang_bazooka"' in prompt:
    print(json.dumps({"type": "result", "is_error": True, "result": "usage limit reached"}))
    sys.exit(1)
entries = json.loads(prompt.split("\nEntries:\n", 1)[1])
flip = lambda t: re.sub(r"\{\w+\}|[^{]+", lambda m: m[0] if m[0].startswith("{") else m[0].swapcase(), t)
if "reviews" in args[args.index("--json-schema") + 1]:
    out = {"reviews": [{"key": e["key"], "back_translation": e["translation"][0], "drift": False, "note": ""}
                       for e in entries]}
else:
    out = {"translations": [{"key": e["key"], "forms": [flip(e["english"])] if "forms" not in e
                             else [flip(e["english_plural"])] * e["forms"]} for e in entries]}
print(json.dumps({"type": "result", "is_error": False, "result": "", "structured_output": out}))
'''


def main():
    if not shutil.which("msgmerge"):
        print("skip: no msgmerge (gettext)")
        return 77
    tool, check = load("lang_translate", "lang-translate.py"), load("lang_check", "lang-check.py")
    work = os.path.join(sys.argv[1], "lang-translate")
    shutil.rmtree(work, ignore_errors=True)
    lang_dir, screens = os.path.join(work, "languages"), os.path.join(work, "screens")
    os.makedirs(lang_dir)
    os.makedirs(screens)
    for name in ("en.pot", "STYLE.md", "glossary.csv", "screens.tsv"):
        shutil.copy(os.path.join(LANG, name), lang_dir)
    with open(os.path.join(screens, "kit-video.png"), "wb") as f:
        f.write(b"\x89PNG fake")
    english = check.read_english(lang_dir)
    # An earlier run: lang_sniper is current, lang_bazooka's English changed since, lang_gone left en.pot
    with open(os.path.join(lang_dir, "pl.po"), "w", encoding="utf-8", newline="\n") as f:
        f.write('msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=UTF-8\\n"\n"Language: pl\\n"\n'
                '"Plural-Forms: nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<12 || n%100>14) ? 1 : 2);\\n"\n'
                '"X-Spot-Check: Ann, 2026-12-01\\n"\n"X-Owner-Acceptance: Bo, 2026-12-17\\n"\n"X-Translation-Status: accepted-final\\n"\n\n'
                'msgctxt "lang_sniper"\nmsgid "Sniper Rifle"\nmsgstr "Karabin snajperski"\n\n'
                'msgctxt "lang_bazooka"\nmsgid "Old Bazooka"\nmsgstr "Stara bazooka"\n\n'
                'msgctxt "lang_gone"\nmsgid "Gone"\nmsgstr "Nie ma"\n')
    model = FakeModel()
    report = os.path.join(work, "pl-report.md")
    printed = io.StringIO()
    with contextlib.redirect_stdout(printed):
        code = tool.main(["pl", "--lang-dir", lang_dir, "--screens", screens, "--report", report], ask=model)
    sys.stdout.write(printed.getvalue())
    failures = []

    def expect(ok, what):
        if not ok:
            failures.append(what)

    expect(code == 0, f"exit code {code}")
    expect(re.search(r"^review: texts 1-\d+ of \d+$", printed.getvalue(), re.M), "the review prints no progress (ROBO-340)")
    first = [c for c in model.calls if "translations" in c["output_config"]["format"]["schema"]["properties"]]
    keys = [e["key"] for c in first for e in sent(c) if not e.get("rejected")]
    expect("lang_sniper" not in keys, "a current translation is sent again")
    expect("lang_bazooka" in keys and "lang_quit" in keys, "a changed or new string is not sent")
    expect(len(keys) == len(set(keys)) == len(english) - 1, f"sent {len(keys)} keys once each, want {len(english) - 1}")
    # Batches per screen: style guide as system prompt, glossary rows, screenshot, context, limits, placeholders
    style = open(os.path.join(LANG, "STYLE.md"), encoding="utf-8").read()
    expect(all(c["system"] == style for c in first), "system prompt is not STYLE.md")
    expect(all(style in c["system"] for c in model.calls), "the review lacks the style guide")
    video = [c for c in first if "kit-video" in c["messages"][0]["content"][-1]["text"].split("\n", 1)[0]]
    expect(video and video[0]["messages"][0]["content"][0]["type"] == "image", "the screen's screenshot is not sent")
    expect(all(len(c["messages"][0]["content"]) == 1 for c in first if c not in video), "an image without its screen")
    batch = sent(video[0])
    fields = {k for e in batch for k in e}
    expect({"key", "english", "context", "placeholders", "max_length"} <= fields, f"entry fields {sorted(fields)}")
    head = video[0]["messages"][0]["content"][-1]["text"].split("\nEntries:\n", 1)[0]
    expect("term,do_not_translate,notes,pl\n" in head and "Robo Violence 2,yes," in head, f"glossary rows:\n{head}")
    # Request: the one config line, the key from the environment (not in the request), structured output
    for c in model.calls:
        expect(c["model"] == tool.CONFIG["model"] and c["output_config"]["effort"] == tool.CONFIG["effort"], "config")
        expect("api_key" not in c and "sk-ant" not in json.dumps(c), "an API key in the request")
    # Retries: lang_shotgun passes the second try with its error sent back; lang_quit fails three times, then stays fuzzy
    retries = [e for c in first for e in sent(c)
               if e.get("rejected")]
    quit_tries = [e for e in retries if e["key"] == "lang_quit"]
    expect(len(quit_tries) == 2, f"lang_quit retried {len(quit_tries)} times, want 2")
    expect(quit_tries and "bogus" in quit_tries[-1]["rejected"][-1]["error"], "the error is not sent back")
    out = {e["msgctxt"]: e for e in check.read_po(os.path.join(lang_dir, "pl.po")) if "msgctxt" in e}
    fuzzy = {k for k, e in out.items() if "fuzzy" in e.get("flags", [])}
    expect(fuzzy == {"lang_quit", "lang_bazooka"}, f"fuzzy keys {sorted(fuzzy)}, want lang_quit and lang_bazooka")
    expect(out["lang_shotgun"]["msgstr"] == ["sHOTGUN"], f"lang_shotgun: {out['lang_shotgun']['msgstr']}")
    expect(out["lang_sniper"]["msgstr"] == ["Karabin snajperski"], "the kept translation changed")
    expect("lang_gone" not in out and list(out) == list(english), "keys or order differ from en.pot")
    plural = out["lang_autobalanceIn"]["msgstr"]
    expect(len(plural) == 3 and plural[2] == "aUTOBALANCE IN {n} SECONDS", f"plural forms {plural}")
    entries = check.read_po(os.path.join(lang_dir, "pl.po"))
    expect(check.header_value(entries, "X-Machine-Translation").startswith(tool.CONFIG["model"]), "no MT header")
    expect(not check.header_value(entries, "X-Spot-Check"), "the old spot check stays after new machine text")
    expect(not check.header_value(entries, "X-Owner-Acceptance"), "the old acceptance stays after new machine text")
    expect(not check.header_value(entries, "X-Translation-Status"), "accepted-final stays after new machine text")
    expect(any("max-length:" in f for e in entries for f in e.get("flags", [])), "en.pot's max-length flags are lost")
    # Report: drift and failed checks, each with its key
    text = open(report, encoding="utf-8").read()
    expect(re.search(r"lang_bazooka.*rocket", text) and re.search(r"lang_quit.*bogus", text), "report:\n" + text)
    # Nothing new: no request
    again = FakeModel()
    tool.main(["pl", "--lang-dir", lang_dir, "--screens", screens, "--report", report], ask=again)
    resent = {e["key"] for c in again.calls for e in sent(c)}
    expect(resent == {"lang_quit", "lang_bazooka"}, f"second run sent {sorted(resent)}, want only the fuzzy keys")
    # ROBO-320 catalogs: packaging/l10n/<ll>/installer.po, no screens; an installer text with % goes back (Inno code)
    l10n = os.path.join(work, "l10n")
    os.makedirs(l10n)
    shutil.copy(os.path.join(ROOT, "packaging", "l10n", "installer.pot"), l10n)
    pack = FakeModel()
    pack.bad = "desktop_comment"
    code = tool.main(["pl", "--catalog", "installer", "--lang-dir", lang_dir, "--l10n-dir", l10n, "--report", report],
                     ask=pack)
    po = os.path.join(l10n, "pl", "installer.po")
    expect(code == 0 and os.path.exists(po), "no packaging/l10n/pl/installer.po")
    pack_first = [c for c in pack.calls if "translations" in c["output_config"]["format"]["schema"]["properties"]]
    expect(all(len(c["messages"][0]["content"]) == 1 for c in pack_first), "a screenshot with an installer text")
    tries = [e for c in pack_first for e in sent(c) if e["key"] == "desktop_comment"]
    expect(len(tries) == 3 and "Inno Setup" in tries[-1]["rejected"][-1]["error"], f"installer rule: {tries}")
    pack_out = {e["msgctxt"]: e for e in check.read_po(po) if "msgctxt" in e}
    expect(pack_out["desktop_comment"].get("flags", [])[-1:] == ["fuzzy"], "an installer text with % is not fuzzy")
    # --box-fit: a too-wide text goes back with test_box_fit's error, then stays fuzzy; a box_fit run that fails
    # without naming keys stops the tool; a key the review skips is fuzzy; a raw control character never reaches the PO
    os.remove(os.path.join(lang_dir, "pl.po"))
    stub = os.path.join(work, "box_fit_stub.py")
    with open(stub, "w", encoding="utf-8") as f:
        f.write("import sys\npo = open(sys.argv[-1], encoding='utf-8').read()\n"
                "if 'broken' in po: print('FAIL: font didn\\'t bake'); sys.exit(1)\n"
                "if 'lang_quit\"' in po: print('FAIL: candidate.po: lang_quit is 300 px wide in its 100 px box'); sys.exit(1)\n")
    exe = os.path.join(work, "box_fit_stub.sh" if os.name != "nt" else "box_fit_stub.bat")
    with open(exe, "w", encoding="utf-8") as f:
        f.write(f'#!/bin/sh\nexec "{sys.executable}" "{stub}" "$@"\n' if os.name != "nt" else f'@"{sys.executable}" "{stub}" %*\n')
    os.chmod(exe, 0o755)
    boxed = FakeModel()
    boxed.quit_ok, boxed.tab, boxed.unreviewed = True, True, "lang_sniper"
    tool.main(["pl", "--lang-dir", lang_dir, "--screens", screens, "--report", report, "--box-fit", exe], ask=boxed)
    out = {e["msgctxt"]: e for e in check.read_po(os.path.join(lang_dir, "pl.po")) if "msgctxt" in e}
    fuzzy = {k for k, e in out.items() if "fuzzy" in e.get("flags", [])}
    quit_tries = [e for c in boxed.calls for e in sent(c) if e["key"] == "lang_quit" and e.get("rejected")]
    expect(quit_tries and "300 px wide" in quit_tries[-1]["rejected"][-1]["error"], "box_fit error not sent back")
    expect({"lang_quit", "lang_sniper", "lang_bazooka"} <= fuzzy, f"box_fit/unreviewed not fuzzy: {sorted(fuzzy)}")
    tries = [e for c in boxed.calls for e in sent(c) if e["key"] == "lang_shotgun" and e.get("rejected")]
    expect(len(tries) == 2 and "control character" in tries[-1]["rejected"][-1]["error"], f"tab not rejected: {tries}")
    try:
        tool.box_fit(exe, 'Language: pl\\nbroken', tool.check.read_english(lang_dir), {"lang_quit": ["x"]})
        expect(False, "a broken box_fit run passes")
    except SystemExit as e:
        expect("bake" in str(e), f"box_fit error: {e}")
    # ROBO-339: --via claude-code sends the same batches through `claude -p` (stub): structured output, CONFIG's model
    # and effort, a scratch folder with only the screenshot, Read as the only tool; a failed call is a failed batch
    os.remove(os.path.join(lang_dir, "pl.po"))
    calls = os.path.join(work, "claude-calls.jsonl")
    stub = os.path.join(work, "claude_stub.py")
    with open(stub, "w", encoding="utf-8") as f:
        f.write(CLAUDE_STUB.replace("CALLS", repr(calls)))
    exe = os.path.join(work, "claude_stub.sh" if os.name != "nt" else "claude_stub.bat")
    with open(exe, "w", encoding="utf-8") as f:
        f.write(f'#!/bin/sh\nexec "{sys.executable}" "{stub}" "$@"\n' if os.name != "nt" else f'@"{sys.executable}" "{stub}" %*\n')
    os.chmod(exe, 0o755)
    code = tool.main(["pl", "--lang-dir", lang_dir, "--screens", screens, "--report", report, "--via", "claude-code",
                      "--claude", exe])
    expect(code == 0, f"--via claude-code exit {code}")
    log = [json.loads(line) for line in open(calls, encoding="utf-8")]
    out = {e["msgctxt"]: e for e in check.read_po(os.path.join(lang_dir, "pl.po")) if "msgctxt" in e}
    expect(out["lang_quit"]["msgstr"] == ["qUIT"], f"lang_quit via claude-code: {out['lang_quit']['msgstr']}")
    expect(out["lang_bazooka"]["msgstr"] == [""], "a batch whose claude call failed got text")
    for c in log:
        a = c["argv"]
        expect(a[:1] == ["-p"] and a[a.index("--output-format") + 1] == "json" and "--json-schema" in a, f"argv {a}")
        expect(a[a.index("--model") + 1] == tool.CONFIG["model"] and a[a.index("--effort") + 1] == tool.CONFIG["effort"],
               f"model/effort {a}")
        expect({"--strict-mcp-config", "--no-session-persistence", "--restricted", "--safe-mode"} <= set(a)
               and "--allowedTools" not in a, f"MCP, session, settings or file confinement not set: {a}")
        expect(c["system"].startswith("# Translation style") or "back into English" in c["system"], "system prompt")
        expect(c["files"] == (["screen.png"] if c["image"] else []), f"scratch folder holds {c['files']}")
        expect(a[a.index("--tools") + 1] == ("Read" if c["image"] else ""), f"tools {a}")
    expect(any(c["image"] for c in log), "no screenshot sent through claude-code")
    expect("claude -p failed: usage limit reached" in open(report, encoding="utf-8").read(), "failure not reported")
    try:
        tool.ask_claude_code(tool.request("s", "x", tool.TRANSLATIONS, "m"), os.path.join(work, "no-such-claude"))
        expect(False, "a missing claude passes")
    except tool.Declined as e:
        expect("claude -p failed" in str(e), f"missing claude: {e}")
    for f in failures:
        print("FAIL", f)
    if not failures:
        print("ok: lang_translate")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
