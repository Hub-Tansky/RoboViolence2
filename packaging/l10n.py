#!/usr/bin/env python3
"""Installer and launcher texts from packaging/l10n (ADR ROBO-320).

installer.pot is the English; <ll>/installer.po the translations (tools/lang-check.py checks them). make-package.py
calls write_inno for the Windows installer, make_deb.py takes deb_summary. The .desktop file is committed with its
Comment[ll]= lines, the MetaInfo file with its store.pot texts; after a change to a .pot or .po, run
`python3 packaging/l10n.py` to rewrite both (test installer_l10n fails until then).
"""
import functools
import importlib.util
import re
import sys
from pathlib import Path
from xml.sax.saxutils import escape

PACKAGING = Path(__file__).resolve().parent
L10N = PACKAGING / "l10n"
DESKTOP = PACKAGING / "linux" / "com.roboviolence.RoboViolence2.desktop"
METAINFO = DESKTOP.with_suffix(".metainfo.xml")

# PO language code -> Inno Setup 6's bundled translation, compiler:Languages\<name>.isl (jrsoftware/issrc Files/Languages)
INNO_LANGUAGES = {
    "ar": "Arabic", "bg": "Bulgarian", "ca": "Catalan", "co": "Corsican", "cs": "Czech", "da": "Danish", "de": "German",
    "es": "Spanish", "fi": "Finnish", "fr": "French", "he": "Hebrew", "hu": "Hungarian", "hy": "Armenian",
    "is": "Icelandic", "it": "Italian", "ja": "Japanese", "ko": "Korean", "nb": "Norwegian", "nl": "Dutch",
    "pl": "Polish", "pt": "Portuguese", "pt_BR": "BrazilianPortuguese", "ru": "Russian", "sk": "Slovak",
    "sl": "Slovenian", "sv": "Swedish", "ta": "Tamil", "tr": "Turkish", "uk": "Ukrainian", "zh_CN": "ChineseSimplified",
}

# Romanian is an upstream unofficial translation, not bundled with Inno Setup.
INNO_LOCAL_LANGUAGES = {"ro": PACKAGING / "windows" / "Romanian.isl"}


@functools.lru_cache(maxsize=None)  # load tools/lang-check.py once
def _lang_check():
    spec = importlib.util.spec_from_file_location("lang_check", PACKAGING.parent / "tools" / "lang-check.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts(path, field, catalog, l10n):
    """{key: text} of a PO file's msgid or msgstr, untranslated and "#, fuzzy" keys left out (ROBO-321). Stops on a
    text lang-check rejects (over max-length, Inno Setup codes): packaging must not rely on CI having run lang-check."""
    check = _lang_check()
    limits = {e["msgctxt"]: check.max_length(e) for e in check.read_po(Path(l10n) / f"{catalog}.pot") if e.get("msgctxt")}
    texts = {}
    for e in check.read_po(path):
        key, text = e.get("msgctxt"), e["msgid"] if field == "msgid" else e["msgstr"][0]
        if key and text and (field == "msgid" or "fuzzy" not in e.get("flags", [])):
            problem = check.packaging_problem(f"{catalog}.pot", key, text, limits.get(key))
            if problem:
                sys.exit(f"{path}: {problem}")
            texts[key] = check.unescape(text)
    return texts


def english(catalog, l10n=L10N):
    """{key: English text} of <catalog>.pot"""
    return _texts(Path(l10n) / f"{catalog}.pot", "msgid", catalog, l10n)


def translations(catalog, l10n=L10N):
    """{language code: {key: text}} of every <ll>/<catalog>.po, sorted by code; stops on a folder name that is not a
    language code"""
    found = {}
    for po in sorted(Path(l10n).glob(f"*/{catalog}.po")):
        if not _lang_check().LANGUAGE_CODE.fullmatch(po.parent.name):
            sys.exit(f"{po}: the folder must be a language code, ll or ll_CC")
        found[po.parent.name] = _texts(po, "msgstr", catalog, l10n)
    return found


def deb_summary():
    return english("installer")["deb_summary"]


def _isl(texts):
    """An Inno Setup messages file that adds the custom messages; UTF-8 with a BOM, as Inno Setup 6 reads it"""
    return "[CustomMessages]\n" + "".join(f"{key}={text}\n" for key, text in texts.items())


def write_inno(out, l10n=L10N):
    """Writes <ll>.isl per language and languages.iss, the [Languages] section roboviolence2.iss includes; returns
    languages.iss. English comes first, so it is the fallback when the OS language has no entry. A language without
    a bundled or local Inno Setup translation stops the build: its wizard pages would stay English."""
    out, source = Path(out), english("installer", l10n)
    lines = ["[Languages]"]
    for code, texts in {"en": {}, **translations("installer", l10n)}.items():
        if code != "en" and code not in INNO_LANGUAGES and code not in INNO_LOCAL_LANGUAGES:
            sys.exit(f"packaging/l10n/{code}: Inno Setup has no bundled or local translation; add it to "
                     "INNO_LANGUAGES or INNO_LOCAL_LANGUAGES, or remove the language")
        isl = out / f"{code}.isl"
        isl.write_text(_isl({**source, **texts}), encoding="utf-8-sig")
        if code in INNO_LOCAL_LANGUAGES:  # committed without a BOM (check-encoding); Inno Setup reads UTF-8 only with one
            wizard = out / f"{code}-wizard.isl"
            wizard.write_text(INNO_LOCAL_LANGUAGES[code].read_text(encoding="utf-8"), encoding="utf-8-sig")
            messages = str(wizard.resolve())
        else:
            bundled = "Default.isl" if code == "en" else f"Languages\\{INNO_LANGUAGES[code]}.isl"
            messages = f"compiler:{bundled}"
        lines.append(f'Name: "{code}"; MessagesFile: "{messages},{isl.resolve()}"')
    include = out / "languages.iss"
    include.write_text("\n".join(lines) + "\n", encoding="utf-8-sig")
    return include


def desktop_text(text, l10n=L10N):
    """The .desktop file text with Comment= from installer.pot and one Comment[ll]= per translation, after it"""
    lines = [line for line in text.splitlines() if not re.match(r"Comment(\[[^]]*\])?=", line)]
    comments = [f"Comment={english('installer', l10n)['desktop_comment']}"]
    comments += [f"Comment[{code}]={texts['desktop_comment']}"
                 for code, texts in translations("installer", l10n).items() if "desktop_comment" in texts]
    at = next(i for i, line in enumerate(lines) if line.startswith("Name=")) + 1
    return "\n".join(lines[:at] + comments + lines[at:]) + "\n"


def metainfo_text(text, l10n=L10N):
    """The MetaInfo file text with <summary> and <description> from store.pot and its translations (ADR ROBO-381):
    the paragraphs of store_long, then store_feature1 to 4 as a list, each English text followed by its translations"""
    source, translated = english("store", l10n), translations("store", l10n)

    def elements(tag, indent, pick):
        lines = [f"{indent}<{tag}>{escape(pick(source))}</{tag}>"]
        return lines + [f'{indent}<{tag} xml:lang="{code}">{escape(found)}</{tag}>'
                        for code, texts in translated.items() if (found := pick(texts))]

    def paragraph(n):
        def pick(texts):
            parts = texts.get("store_long", "").split("\n\n")
            return parts[n] if len(parts) == len(paragraphs) else ""  # a different split can't be matched to English
        return pick

    paragraphs = source["store_long"].split("\n\n")
    lines = elements("summary", "  ", lambda texts: texts.get("store_summary", "")) + ["  <description>"]
    for n in range(len(paragraphs)):
        lines += elements("p", "    ", paragraph(n))
    lines.append("    <ul>")
    for n in range(1, 5):
        lines += elements("li", "      ", lambda texts, key=f"store_feature{n}": texts.get(key, ""))
    lines += ["    </ul>", "  </description>"]
    kept = re.sub(r"(?ms)^  <summary.*?^  </description>\n", "", text)
    head, name, rest = kept.partition("  <name>Robo Violence 2</name>\n")
    return head + name + "\n".join(lines) + "\n" + rest


if __name__ == "__main__":
    DESKTOP.write_text(desktop_text(DESKTOP.read_text(encoding="utf-8")), encoding="utf-8", newline="\n")
    METAINFO.write_text(metainfo_text(METAINFO.read_text(encoding="utf-8")), encoding="utf-8", newline="\n")
    print(DESKTOP, METAINFO, sep="\n")
