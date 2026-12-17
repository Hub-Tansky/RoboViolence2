#!/usr/bin/env python3
"""Machine translation first (ROBO-321, ADR ROBO-321): translates content/languages/en.pot into <ll>.po with Claude.

1. `msgmerge` updates <ll>.po from en.pot (a new language starts from its Plural-Forms). Committed translations whose
   English is unchanged stay; the PO's git history is the translation memory.
2. Only new, changed and "#, fuzzy" strings go to the model (a fuzzy text is replaced: delete the flag after a fix), one batch per screen (content/languages/screens.tsv):
   STYLE.md as the system prompt, the glossary's rows for <ll>, the screen's screenshot (tools/lang-kit.py) and each
   key with its context, length limit and placeholders.
3. Each answer is checked as tools/lang-check.py does (placeholders, colour tags, plural forms, font letters) and, with
   --box-fit, by the text-fit test (test_box_fit); without it by max-length. Failures go back with their error at most
   twice; what still fails is written "#, fuzzy" (the game shows English).
4. A second pass back-translates every new text and flags meaning or tone drift: flagged keys are written "#, fuzzy".
5. The report (--report) lists drift and failures. The PO gets an X-Machine-Translation header and loses X-Spot-Check
   and X-Owner-Acceptance: tools/lang-check.py fails it until a native speaker has checked it or the owner accepts it
   (content/languages/README.md, Ship a language).

--catalog installer or store translates packaging/l10n/<catalog>.pot into packaging/l10n/<ll>/<catalog>.po instead
(no screens; max-length is a hard limit there, ADR ROBO-320).

Usage: tools/lang-translate.py <ll> [--catalog game|installer|store] [--screens DIR] [--box-fit EXE] [--report FILE]
       [--via api|claude-code] [--claude EXE] [--dry-run] [--lang-dir DIR] [--l10n-dir DIR]
Needs gettext (msgmerge) and the `anthropic` package (pip install anthropic). The key comes from ANTHROPIC_API_KEY
(or an `ant auth login` profile), never from the repo. --dry-run prints the batches and calls nothing. --via claude-code sends the same requests through Claude Code
(`claude -p`, signed in with a Claude subscription) instead: no key, counts against the plan's usage limits
(ADR ROBO-339).
"""
import argparse
import base64
import contextlib
import csv
import datetime
import importlib.util
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# The one config line: translating and reviewing model, effort and output limit
CONFIG = {"model": "claude-opus-5-5", "review_model": "claude-opus-5-5", "effort": "high", "max_tokens": 32000}
BATCH = 40  # keys per request at most
RETRIES = 2  # failed checks go back to the model at most this often
FONTS = {"title": "Teko-SemiBold", "title-bold": "Teko-Bold", "body": "BarlowSemiCondensed-Medium",
         "body-strong": "BarlowSemiCondensed-SemiBold"}  # test_box_fit's fonts, as tests/CMakeLists.txt passes them
PLURAL_FORMS = {  # Plural-Forms of a new <ll>.po (GNU gettext's table); other languages: write the header by hand
    "pl": "nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<12 || n%100>14) ? 1 : 2);",
    "cs": "nplurals=3; plural=(n==1) ? 0 : (n>=2 && n<=4) ? 1 : 2;",
    "sk": "nplurals=3; plural=(n==1) ? 0 : (n>=2 && n<=4) ? 1 : 2;",
    "de": "nplurals=2; plural=(n != 1);", "es": "nplurals=2; plural=(n != 1);", "it": "nplurals=2; plural=(n != 1);",
    "nl": "nplurals=2; plural=(n != 1);", "sv": "nplurals=2; plural=(n != 1);", "hu": "nplurals=2; plural=(n != 1);",
    "fr": "nplurals=2; plural=(n > 1);", "pt_BR": "nplurals=2; plural=(n > 1);", "tr": "nplurals=2; plural=(n > 1);",
    "ro": "nplurals=3; plural=(n==1 ? 0 : (n==0 || (n%100 > 0 && n%100 < 20)) ? 1 : 2);",
}
TRANSLATIONS = {"type": "object", "additionalProperties": False, "required": ["translations"], "properties": {
    "translations": {"type": "array", "items": {
        "type": "object", "additionalProperties": False, "required": ["key", "forms"],
        "properties": {"key": {"type": "string"}, "forms": {"type": "array", "items": {"type": "string"}}}}}}}
REVIEWS = {"type": "object", "additionalProperties": False, "required": ["reviews"], "properties": {
    "reviews": {"type": "array", "items": {
        "type": "object", "additionalProperties": False, "required": ["key", "back_translation", "drift", "note"],
        "properties": {"key": {"type": "string"}, "back_translation": {"type": "string"}, "drift": {"type": "boolean"},
                       "note": {"type": "string"}}}}}}
REVIEW_PROMPT = ("You check machine translations of a video game's interface. For each entry, translate the {ll} text "
                 "back into English without looking at the English source, then compare. Set drift to true when the "
                 "meaning differs, something is added or lost, or the tone breaks the style guide (formal address, "
                 "gendered wording about players, swearing, a joke turned literal). note: one short sentence why.")


def load_check():
    spec = importlib.util.spec_from_file_location("lang_check", os.path.join(ROOT, "tools", "lang-check.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


check = load_check()


def escape(text):
    return text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")


def merge(source, target, ll, path):
    """msgmerge the target PO (or a new header) with the source catalog into path; returns read_po of the result"""
    po = target
    if not os.path.exists(po):
        if ll not in PLURAL_FORMS:
            raise SystemExit(f"lang-translate: no {target} and no Plural-Forms for {ll}: create it with a header")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(f'msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=UTF-8\\n"\n"Language: {ll}\\n"\n'
                    f'"Plural-Forms: {PLURAL_FORMS[ll]}\\n"\n')
        po = path
    subprocess.run(["msgmerge", "--quiet", "--no-fuzzy-matching", "--no-wrap", "-o", path, po, source], check=True)
    return check.read_po(path)


def nplurals(header):
    m = re.search(r"Plural-Forms:[^\\]*nplurals\s*=\s*(\d+)", header)
    return int(m[1]) if m else 2


def pending(merged, english):
    """Keys to translate, in en.pot order: no text, an empty plural form or "#, fuzzy" """
    have = {e["msgctxt"]: e for e in merged if "msgctxt" in e}
    return [k for k in english if k not in have or not all(have[k].get("msgstr", [""]))
            or "fuzzy" in have[k].get("flags", [])]


def read_screens(lang_dir):
    """{key: [screen]} from screens.tsv"""
    screens = {}
    with open(os.path.join(lang_dir, "screens.tsv"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or "\t" not in line:
                continue
            key, names = line.rstrip("\n").split("\t", 1)
            screens[key] = names.split(",")
    return screens


def batches(keys, screens):
    """[(screen or None, [key])]: each key with the screen that shows most of the pending keys, BATCH keys at most"""
    count = {}
    for k in keys:
        for s in screens.get(k, []):
            count[s] = count.get(s, 0) + 1
    groups = {}
    for k in keys:
        names = screens.get(k)
        groups.setdefault(max(names, key=lambda s: (count[s], s)) if names else None, []).append(k)
    out = []
    for screen in sorted(groups, key=lambda s: (s is None, s or "")):
        out += [(screen, groups[screen][i:i + BATCH]) for i in range(0, len(groups[screen]), BATCH)]
    return out


def glossary(lang_dir, ll):
    """The glossary as CSV with the columns term, do_not_translate, notes and <ll>"""
    out = io.StringIO()
    writer = csv.writer(out, lineterminator="\n")
    writer.writerow(["term", "do_not_translate", "notes", ll])
    with open(os.path.join(lang_dir, "glossary.csv"), encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            writer.writerow([row["term"], row["do_not_translate"], row["notes"], row.get(ll, "")])
    return out.getvalue()


def entry_for_model(en, forms, current, rejected):
    """One key as the model gets it: English, context, limit, placeholders, plural count, earlier tries"""
    e = {"key": en["msgctxt"], "english": check.unescape(en["msgid"]), "context": " ".join(en.get("comments", [])),
         "max_length": check.max_length(en),
         "placeholders": sorted(check.placeholders(en["msgid"] + en.get("msgid_plural", "")))}
    if "msgid_plural" in en:
        e["english_plural"], e["forms"] = check.unescape(en["msgid_plural"]), forms
    if current:
        e["current"] = [check.unescape(t) for t in current]
    if rejected:
        e["rejected"] = rejected
    return e


def request(system, text, schema, model, image=None):
    """The Messages API request (anthropic SDK keyword arguments): adaptive thinking, the effort and max_tokens of
    CONFIG, structured JSON output, server-side refusal fallback"""
    content = [{"type": "text", "text": text}]
    if image:
        content.insert(0, {"type": "image", "source": {"type": "base64", "media_type": "image/png",
                                                       "data": base64.standard_b64encode(image).decode("ascii")}})
    return {"model": model, "max_tokens": CONFIG["max_tokens"], "system": system, "thinking": {"type": "adaptive"},
            "output_config": {"effort": CONFIG["effort"], "format": {"type": "json_schema", "schema": schema}},
            "messages": [{"role": "user", "content": content}],
            "betas": ["server-side-fallback-2026-07-01"], "fallbacks": "default"}


class Declined(Exception):
    pass


def ask_claude(kwargs):
    """Sends one request with the anthropic SDK; the client reads ANTHROPIC_API_KEY (or an `ant auth login` profile)"""
    import anthropic  # only here: the checks and tests need no SDK

    client = getattr(ask_claude, "client", None) or anthropic.Anthropic()
    ask_claude.client = client
    with client.beta.messages.stream(**kwargs) as stream:
        message = stream.get_final_message()
    if message.stop_reason in ("refusal", "max_tokens"):
        raise Declined(f"{message.stop_reason} (request {message._request_id})")
    return json.loads(next(b.text for b in message.content if b.type == "text"))


def ask_claude_code(kwargs, exe="claude"):
    """Sends one request through Claude Code (`claude -p`, ROBO-339): runs on a Claude subscription, no API key. Same
    system prompt, text, JSON schema, model and effort; the run sits in a scratch folder holding only the screenshot,
    with Read as its only tool and the file tools confined to that folder (--restricted), no CLAUDE.md, skills, hooks
    or plugins (--safe-mode), no MCP servers and no saved session. Any failure is Declined: the batch stays empty"""
    content = kwargs["messages"][0]["content"]
    text = content[-1]["text"]
    image = next((c for c in content if c["type"] == "image"), None)
    with tempfile.TemporaryDirectory() as tmp:
        system = os.path.join(tmp, "..", os.path.basename(tmp) + "-system.md")
        with open(system, "w", encoding="utf-8") as f:
            f.write(kwargs["system"])
        if image:
            with open(os.path.join(tmp, "screen.png"), "wb") as f:
                f.write(base64.standard_b64decode(image["source"]["data"]))
            text = "First read the screenshot screen.png with the Read tool: it shows the screen these texts are on.\n" + text
        args = [shutil.which(exe) or exe, "-p", "--output-format", "json",
                "--json-schema", json.dumps(kwargs["output_config"]["format"]["schema"]),
                "--model", kwargs["model"], "--effort", kwargs["output_config"]["effort"],
                "--system-prompt-file", system, "--tools", "Read" if image else "", "--restricted", "--safe-mode",
                "--strict-mcp-config", "--no-session-persistence"]
        try:
            r = subprocess.run(args, input=text, capture_output=True, encoding="utf-8", cwd=tmp, timeout=3600)
        except (OSError, subprocess.TimeoutExpired) as e:
            raise Declined(f"claude -p failed: {e}")
        finally:
            os.remove(system)
    try:
        out = json.loads(r.stdout)
        if out.get("is_error") or r.returncode:
            raise Declined(f"claude -p failed: {str(out.get('result', ''))[:300]}")
        return out.get("structured_output") or json.loads(out["result"])
    except (ValueError, KeyError, AttributeError, TypeError):
        raise Declined(f"claude -p failed: {(r.stderr or r.stdout).strip()[:300]}")


def problems(en, forms, n, source="en.pot"):
    """Why a translation can't ship: tools/lang-check.py's rules for one entry, plus letters the font lacks (game) or
    the packaging rules (packaging/l10n: hard max-length, no codes in installer texts)"""
    if len(forms) != (n if "msgid_plural" in en else 1):
        return [f"{len(forms)} forms, want {n if 'msgid_plural' in en else 1}"]
    if not all(f.strip() for f in forms):
        return ["an empty form"]
    if any(re.search(r"[\x00-\x09\x0b-\x1f]", f) for f in forms):
        return ["a control character (tab, colour byte, ...): write colours as tags, line breaks as real breaks"]
    out = []
    for text in forms:
        text = escape(text)
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            check.check_text("", en["msgctxt"], text, en["msgid"], check.placeholders(en["msgid"] + en.get("msgid_plural", "")),
                             source == "en.pot")
        out += [line.split(": ", 1)[1] for line in printed.getvalue().splitlines()]
        packaging = source != "en.pot" and check.packaging_problem(source, en["msgctxt"], text, check.max_length(en))
        if packaging:
            out.append(packaging)
        dropped = check.placeholders(en["msgid"]) - check.placeholders(text)
        if "msgid_plural" not in en and dropped:
            out.append(f"drops placeholders {sorted(dropped)}")
    return out


def too_long(en, forms):
    """Without test_box_fit: longer than max_length, or than the English where that is longer (the game shrinks it)"""
    limit = check.max_length(en)
    if limit is not None:
        limit = max(limit, len(check.unescape(en["msgid"])))
    return [f"{len(f)} letters, max_length {limit}" for f in forms if limit is not None and len(f) > limit]


def box_fit(exe, header, english, accepted):
    """{key: [problem]} from test_box_fit for the accepted texts (a temporary PO)"""
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "candidate.po")
        write_po(path, header, english, {k: (f, False) for k, f in accepted.items()}, all_keys=False)
        fonts = [f"{k}={os.path.join(ROOT, 'tests', 'data', v + '-subset.ttf')}" for k, v in FONTS.items()]
        r = subprocess.run([exe, os.path.join(ROOT, "content", "languages", "en.pot"), *fonts, "--", path],
                           capture_output=True, encoding="utf-8")
    out = {}
    for m in re.finditer(r"FAIL: candidate\.po: (\S+) is (.*)", r.stdout):
        out.setdefault(m[1], []).append(f"too wide: {m[2]}")
    if r.returncode and not out:
        raise SystemExit(f"lang-translate: {exe} failed without naming a key:\n{r.stdout}{r.stderr}")
    return out


def translate(ll, todo, english, merged, n, screens, screens_dir, lang_dir, source, ask, box_exe, header, log):
    """{key: (forms, fuzzy)} for the pending keys, and {key: last problems} of those that still fail; screens is
    {key: [screen]}, empty for the packaging catalogs"""
    have = {e["msgctxt"]: e for e in merged if "msgctxt" in e}
    style = open(os.path.join(lang_dir, "STYLE.md"), encoding="utf-8").read()
    terms = glossary(lang_dir, ll)
    result, failed, missing = {}, {}, set()
    for screen, keys in batches(todo, screens):
        image = None
        if screen:
            png = os.path.join(screens_dir, screen + ".png")
            if os.path.exists(png):
                image = open(png, "rb").read()
            else:
                missing.add(screen)
        rejected, left = {}, keys
        for attempt in range(RETRIES + 1):
            entries = [entry_for_model(english[k], n, have.get(k, {}).get("msgstr") if attempt == 0 else None,
                                       rejected.get(k)) for k in left]
            text = (f"Translate into {ll}. Screen: {screen or 'none'}{'' if image else ' (no screenshot)'}. Catalog: {source}"
                    f"{'' if source == 'en.pot' else ' (installer or store text: max_length is a hard limit)'}. "
                    f"Plural entries need {n} forms in the order of: {header_plural(header)}\n"
                    f"Glossary ({ll} column wins):\n{terms}"
                    "Return one item per key; forms: the text, or the plural forms. Write real line breaks, not \\n.\n"
                    f"Entries:\n{json.dumps(entries, ensure_ascii=False, indent=1)}")
            try:
                answer = {t["key"]: t["forms"] for t in ask(request(style, text, TRANSLATIONS, CONFIG["model"], image))["translations"]}
            except Declined as e:
                answer, stopped = {}, str(e)
                log(f"{screen}: model stopped: {e}")
            else:
                stopped = None
            accepted, bad = {}, {}
            for k in left:
                forms = answer.get(k)
                p = [f"no answer: {stopped}" if stopped else "no answer"] if forms is None else problems(
                    english[k], forms, n, source)
                if not p and not box_exe and source == "en.pot":
                    p = too_long(english[k], forms)
                (bad.__setitem__(k, p) if p else accepted.__setitem__(k, forms))
            if box_exe and accepted:
                for k, p in box_fit(box_exe, header, english, accepted).items():
                    bad[k] = p
                    accepted.pop(k, None)
            for k, forms in accepted.items():
                result[k] = (forms, False)
            for k, p in bad.items():
                rejected.setdefault(k, []).append({"text": answer.get(k), "error": "; ".join(p)})
                if answer.get(k) and len(answer[k]) == (n if "msgid_plural" in english[k] else 1) and not any(
                        re.search(r"[\x00-\x09\x0b-\x1f]", f) for f in answer[k]):
                    result[k] = (answer[k], True)
                failed[k] = p
            left = list(bad)
            for k in accepted:
                failed.pop(k, None)
            log(f"{screen or 'no screen'}: {len(keys)} keys, try {attempt + 1}: {len(left)} failed")
            if not left:
                break
    return result, failed, missing


def header_plural(header):
    m = re.search(r"Plural-Forms:\s*([^\\]*)", header)
    return m[1] if m else "nplurals=2; plural=(n != 1);"


def review(ll, result, english, ask, lang_dir, log=lambda line: None):
    """{key: (back_translation, note)} of the texts the back-translation flags; log gets a line per request"""
    style = REVIEW_PROMPT.format(ll=ll) + "\n\nThe translators' style guide:\n\n" + open(
        os.path.join(lang_dir, "STYLE.md"), encoding="utf-8").read()
    keys = [k for k, (_, fuzzy) in result.items() if not fuzzy]
    flagged = {}
    for i in range(0, len(keys), BATCH * 2):
        entries = [{"key": k, "translation": result[k][0], "context": " ".join(english[k].get("comments", []))}
                   for k in keys[i:i + BATCH * 2]]
        log(f"review: texts {i + 1}-{i + len(entries)} of {len(keys)}")
        text = f"Back-translate these {ll} texts and flag drift.\nEntries:\n{json.dumps(entries, ensure_ascii=False, indent=1)}"
        try:
            answer = ask(request(style, text, REVIEWS, CONFIG["review_model"]))["reviews"]
        except Declined as e:
            answer = [{"key": k["key"], "back_translation": "", "drift": True, "note": f"review stopped: {e}"} for k in entries]
        answered = {r["key"] for r in answer}
        for r in answer:
            if r["drift"] and r["key"] in result:
                flagged[r["key"]] = (r["back_translation"], r["note"])
        for e in entries:
            if e["key"] not in answered:
                flagged[e["key"]] = ("", "no review: the review model skipped this key")
    return flagged


def write_po(path, header, english, texts, all_keys=True):
    """<ll>.po in en.pot's order: en.pot's comments and flags, "#, fuzzy" where marked; texts {key: (forms, fuzzy)}
    with unescaped forms. all_keys: untranslated keys too, with empty texts"""
    out = ["# Machine-translated by tools/lang-translate.py (ROBO-321); edit freely; the next run keeps every text without a fuzzy flag.",
           'msgid ""', 'msgstr ""'] + [f'"{line}\\n"' for line in header.split("\\n") if line]
    for key, en in english.items():
        if key not in texts and not all_keys:
            continue
        forms, fuzzy = texts.get(key, ([""] * (nplurals(header) if "msgid_plural" in en else 1), False))
        out.append("")
        out += ["#. " + c for c in en.get("comments", [])]
        flags = [f for f in en.get("flags", []) if f != "fuzzy"] + (["fuzzy"] if fuzzy else [])
        if flags:
            out.append("#, " + ", ".join(flags))
        out += [f'msgctxt "{key}"', f'msgid "{en["msgid"]}"']
        if "msgid_plural" in en:
            out.append(f'msgid_plural "{en["msgid_plural"]}"')
            out += [f'msgstr[{i}] "{escape(f)}"' for i, f in enumerate(forms)]
        else:
            out.append(f'msgstr "{escape(forms[0])}"')
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")


def write_report(path, ll, sent, failed, flagged, result, english, missing):
    def cell(text):
        return str(text).replace("|", "\\|").replace("\n", " / ")

    lines = [f"# {ll}: machine translation report", "",
             f"{datetime.date.today()}, {CONFIG['model']} (review {CONFIG['review_model']}), effort {CONFIG['effort']}. "
             f"Sent {len(sent)} keys; {len(failed)} still fail the checks, {len(flagged)} flagged by the back-translation. "
             "Both stay `#, fuzzy` (the game shows English) until a person fixes or accepts them and removes the flag.",
             "", "## Failed checks", "", "| Key | English | Last text | Problem |", "|---|---|---|---|"]
    lines += [f"| {k} | {cell(check.unescape(english[k]['msgid']))} | {cell(' / '.join(result.get(k, ([''],))[0]))} | "
              f"{cell('; '.join(p))} |" for k, p in failed.items()]
    lines += ["", "## Meaning or tone drift", "", "| Key | English | Translation | Back-translation | Note |",
              "|---|---|---|---|---|"]
    lines += [f"| {k} | {cell(check.unescape(english[k]['msgid']))} | {cell(' / '.join(result[k][0]))} | {cell(b)} | "
              f"{cell(note)} |" for k, (b, note) in flagged.items()]
    if missing:
        lines += ["", "## Screens without a screenshot", "", ", ".join(sorted(missing))
                  + ": run tools/lang-kit.py and pass its screens folder as --screens"]
    lines += ["", "## Keys sent", "", ", ".join(sent),
              "", "Before shipping: the spot check or owner acceptance in content/languages/README.md, Ship a language."]
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def main(args, ask=ask_claude):
    p = argparse.ArgumentParser(description="Translate content/languages/en.pot into <ll>.po with Claude (ROBO-321)")
    p.add_argument("ll", help="language code, as the file name: pl, pt_BR")
    p.add_argument("--catalog", choices=("game", "installer", "store"), default="game",
                   help="game: content/languages/<ll>.po; installer, store: packaging/l10n/<ll>/<catalog>.po")
    p.add_argument("--lang-dir", default=os.path.join(ROOT, "content", "languages"))
    p.add_argument("--l10n-dir", default=os.path.join(ROOT, "packaging", "l10n"))
    p.add_argument("--screens", default=os.path.join(ROOT, "build", "lang-kit", "screens"),
                   help="tools/lang-kit.py's screenshots (its <out dir>/screens)")
    p.add_argument("--box-fit", help="test_box_fit executable (build/<preset>/runtime/test_box_fit)")
    p.add_argument("--report", help="default build/lang-translate/<ll>-<catalog>-report.md")
    p.add_argument("--dry-run", action="store_true", help="print the batches, call nothing")
    p.add_argument("--via", choices=("api", "claude-code"), default="api",
                   help="api: the anthropic SDK and an API key; claude-code: `claude -p` on a Claude subscription")
    p.add_argument("--claude", default="claude", help="the Claude Code executable for --via claude-code")
    o = p.parse_args(args)
    if o.via == "claude-code" and ask is ask_claude:
        ask = lambda kwargs: ask_claude_code(kwargs, o.claude)  # noqa: E731
    if not re.fullmatch(r"[a-z]{2,3}(_[A-Z]{2})?", o.ll):
        p.error("language code like pl or pt_BR")
    game = o.catalog == "game"
    folder, source = (o.lang_dir, "en.pot") if game else (o.l10n_dir, o.catalog + ".pot")
    target = os.path.join(o.lang_dir, o.ll + ".po") if game else os.path.join(o.l10n_dir, o.ll, o.catalog + ".po")
    english = check.read_english(folder, source)
    screens = read_screens(o.lang_dir) if game else {}
    with tempfile.TemporaryDirectory() as tmp:
        merged = merge(os.path.join(folder, source), target, o.ll, os.path.join(tmp, "merged.po"))
    header = next(e["msgstr"][0] for e in merged if "msgctxt" not in e and e.get("msgid") == "")
    header = "\\n".join(line for line in header.split("\\n") if line and not line.startswith(
        ("X-Spot-Check:", "X-Owner-Acceptance:", "X-Translation-Status:", "X-Machine-Translation:")))
    n = nplurals(header)
    todo = pending(merged, english)
    if o.dry_run:
        for screen, keys in batches(todo, screens):
            print(f"{screen or 'no screen'}: {len(keys)} keys")
        print(f"{len(todo)} keys to send")
        return 0
    texts = {e["msgctxt"]: ([check.unescape(t) for t in e["msgstr"]], "fuzzy" in e.get("flags", []))
             for e in merged if e.get("msgctxt") in english and any(e.get("msgstr", []))}
    name = os.path.relpath(target, folder)
    if not todo:
        print(f"{name}: nothing new to translate")
        return 0
    result, failed, missing = translate(o.ll, todo, english, merged, n, screens, o.screens, o.lang_dir, source, ask,
                                        o.box_fit if game else None, header, print)
    flagged = review(o.ll, result, english, ask, o.lang_dir, print)
    for k in flagged:
        result[k] = (result[k][0], True)
    texts.update(result)
    header += f"\\nX-Machine-Translation: {CONFIG['model']}, {datetime.date.today()}"
    write_po(target, header, english, texts)
    report = o.report or os.path.join(ROOT, "build", "lang-translate", f"{o.ll}-{o.catalog}-report.md")
    write_report(report, o.ll, todo, failed, flagged, result, english, missing)
    print(f"{name}: {len(todo)} sent, {len(failed)} fail the checks, {len(flagged)} drift; report {report}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
