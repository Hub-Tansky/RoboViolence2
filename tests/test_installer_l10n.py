#!/usr/bin/env python3
"""ROBO-320: packaging/l10n.py turns packaging/l10n/<ll>/installer.po into Inno Setup languages and .desktop comments,
and store.po into the MetaInfo file (ROBO-381); tools/lang-check.py checks installer.pot, store.pot and their translations.

Usage: test_installer_l10n.py <scratch dir>
"""
import importlib.util
import os
import re
import shutil
import subprocess
import sys
from xml.etree import ElementTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECK = os.path.join(ROOT, "tools", "lang-check.py")
L10N = os.path.join(ROOT, "packaging", "l10n")
PL_INSTALLER = 'msgid ""\nmsgstr "Language: pl\\n"\n\nmsgctxt "desktop_comment"\nmsgid "x"\nmsgstr "Strzelanka"\n\n' \
               'msgctxt "inno_privacyPolicy"\nmsgid "x"\nmsgstr "Polityka prywatności"\n'
failures = 0


def expect(case, ok, detail=""):
    global failures
    if not ok:
        print(f"FAIL {case}" + (f": {detail}" if detail else ""))
        failures += 1


def load_l10n():
    spec = importlib.util.spec_from_file_location("l10n", os.path.join(ROOT, "packaging", "l10n.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def fixture(scratch, po_name, text):
    """A copy of packaging/l10n with one translation"""
    d = os.path.join(scratch, "l10n")
    shutil.rmtree(d, ignore_errors=True)
    shutil.copytree(L10N, d, ignore=shutil.ignore_patterns("??", "??_??", "README.md"))
    os.makedirs(os.path.join(d, "pl"))
    with open(os.path.join(d, "pl", po_name), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return d


def check(scratch, l10n):
    lang = os.path.join(scratch, "lang")
    shutil.rmtree(lang, ignore_errors=True)
    os.makedirs(lang)
    shutil.copy(os.path.join(ROOT, "content", "languages", "en.pot"), lang)
    return subprocess.run([sys.executable, "-B", CHECK, lang, l10n], capture_output=True, encoding="utf-8")


def main():
    scratch = os.path.join(sys.argv[1], "installer-l10n")
    shutil.rmtree(scratch, ignore_errors=True)
    os.makedirs(scratch)
    l10n = load_l10n()

    # The repo's catalogs pass, and the committed .desktop file matches them
    r = check(scratch, L10N)
    expect("repo catalogs", r.returncode == 0, r.stdout)
    with open(os.path.join(ROOT, "packaging", "linux", "com.roboviolence.RoboViolence2.desktop"), encoding="utf-8") as f:
        desktop = f.read()
    expect("desktop up to date", l10n.desktop_text(desktop) == desktop, "run python3 packaging/l10n.py")
    metainfo = l10n.METAINFO.read_text(encoding="utf-8")
    expect("metainfo up to date", l10n.metainfo_text(metainfo) == metainfo, "run python3 packaging/l10n.py")
    # Every {cm:...} / CustomMessage(...) in the .iss is an installer.pot key or one of Inno's own messages
    with open(os.path.join(ROOT, "packaging", "windows", "roboviolence2.iss"), encoding="utf-8") as f:
        iss = f.read()
    used = set(re.findall(r"\{cm:(\w+)", iss)) | set(re.findall(r"CustomMessage\('(\w+)'\)", iss))
    unknown = used - set(l10n.english("installer")) - {"CreateDesktopIcon", "AdditionalIcons", "UninstallProgram",
                                                        "LaunchProgram"}
    expect("iss messages", used and not unknown, sorted(unknown))
    # The .deb summary: test_make_deb reads it back from the package
    expect(".deb summary", l10n.deb_summary() == "free top-down multiplayer arena shooter", l10n.deb_summary())

    # A translation: Inno [Languages] with the bundled Polish.isl, an override .isl, a Comment[pl]= line
    d = fixture(scratch, "installer.po", PL_INSTALLER)
    out = os.path.join(scratch, "inno")
    os.makedirs(out)
    include = l10n.write_inno(out, d)
    with open(include, encoding="utf-8-sig") as f:
        languages = f.read()
    expect("english first", languages.splitlines()[1].startswith('Name: "en"; MessagesFile: "compiler:Default.isl,'),
           languages)
    expect("polish bundled", 'Name: "pl"; MessagesFile: "compiler:Languages\\Polish.isl,' in languages, languages)
    with open(os.path.join(out, "pl.isl"), "rb") as f:
        isl = f.read()
    expect("isl BOM", isl.startswith(b"\xef\xbb\xbf"))
    isl = isl.decode("utf-8-sig").replace("\r\n", "\n")  # write_text writes CRLF on Windows; Inno reads both
    expect("isl translated", "[CustomMessages]\n" in isl and "inno_privacyPolicy=Polityka prywatności\n" in isl, isl)
    english_no_master = l10n.english("installer")["inno_noMaster"]
    expect("isl falls back to English", f"inno_noMaster={english_no_master}\n" in isl, isl)
    text = l10n.desktop_text(desktop, d)
    expect("desktop Comment[pl]", "\nComment[pl]=Strzelanka\n" in text and "Name[pl]" not in text, text)
    expect("desktop keeps English", f"\nComment={l10n.english('installer')['desktop_comment']}\n" in text, text)

    # Romanian's wizard translation is vendored because Inno Setup does not bundle it.
    os.rename(os.path.join(d, "pl"), os.path.join(d, "ro"))
    include = l10n.write_inno(out, d)
    languages = include.read_text(encoding="utf-8-sig")
    romanian = os.path.join(out, "ro-wizard.isl")
    expect("romanian wizard", f'Name: "ro"; MessagesFile: "{os.path.realpath(romanian)},' in languages, languages)
    with open(romanian, "rb") as f:
        expect("romanian wizard BOM", f.read(3) == b"\xef\xbb\xbf")
    wizard = l10n.INNO_LOCAL_LANGUAGES["ro"].read_text(encoding="utf-8")
    expect("romanian language id", "LanguageID=$0418" in wizard)
    expect("romanian unicode", "Licenț" in wizard or "Licenţ" in wizard)

    # A language Inno Setup has no translation for fails the build instead of shipping English wizard pages
    d = fixture(scratch, "installer.po", PL_INSTALLER)
    os.rename(os.path.join(d, "pl"), os.path.join(d, "eo"))
    try:
        l10n.write_inno(out, d)
        expect("no bundled translation", False, "eo passed")
    except SystemExit as e:
        expect("no bundled translation", "eo" in str(e), str(e))

    # Packaging stops on a text lang-check rejects, even if CI didn't run (Inno Setup would expand {app})
    d = fixture(scratch, "installer.po", 'msgctxt "inno_privacyPolicy"\nmsgid "x"\nmsgstr "{app}"\n')
    try:
        l10n.write_inno(out, d)
        expect("package checks texts", False, "{app} passed")
    except SystemExit as e:
        expect("package checks texts", "Inno Setup" in str(e), str(e))

    # ROBO-321: a fuzzy text (machine translation that failed a check or awaits review) ships as English, unchecked
    d = fixture(scratch, "installer.po", '#, fuzzy\nmsgctxt "inno_privacyPolicy"\nmsgid "x"\nmsgstr "{app}"\n')
    l10n.write_inno(out, d)
    with open(os.path.join(out, "pl.isl"), encoding="utf-8-sig") as f:
        isl = f.read().replace("\r\n", "\n")
    policy = l10n.english("installer")["inno_privacyPolicy"]
    expect("fuzzy ships English", "{app}" not in isl and f"inno_privacyPolicy={policy}\n" in isl, isl)

    # ROBO-381: MetaInfo texts, escaped; a long text split into other paragraphs than the English stays out
    d = fixture(scratch, "store.po", 'msgid ""\nmsgstr "Language: pl\\n"\n\n'
                'msgctxt "store_summary"\nmsgid "x"\nmsgstr "Broń & kule"\n\n'
                'msgctxt "store_long"\nmsgid "x"\nmsgstr "Jeden akapit"\n\n'
                'msgctxt "store_feature2"\nmsgid "x"\nmsgstr "Dwa"\n')
    text = l10n.metainfo_text(metainfo, d)
    expect("metainfo summary", '</summary>\n  <summary xml:lang="pl">Broń &amp; kule</summary>\n  <description>' in text, text)
    expect("metainfo paragraphs", "Jeden akapit" not in text, text)
    expect("metainfo feature", '</li>\n      <li xml:lang="pl">Dwa</li>\n' in text and 'xml:lang="de"' not in text, text)
    expect("metainfo is XML", ElementTree.fromstring(text.encode()).findtext("id") == "com.roboviolence.RoboViolence2")

    # lang-check on the packaging catalogs
    cases = [
        ("installer good", "installer.po", PL_INSTALLER, False, "ok: translations"),
        ("installer brace", "installer.po", 'msgctxt "inno_privacyPolicy"\nmsgid "x"\nmsgstr "Polityka {a}"\n', True,
         "Inno Setup"),
        ("installer percent", "installer.po", 'msgctxt "inno_privacyPolicy"\nmsgid "x"\nmsgstr "100%"\n', True,
         "Inno Setup"),
        ("installer backslash", "installer.po", 'msgctxt "inno_privacyPolicy"\nmsgid "x"\nmsgstr "a\\\\tb"\n', True,
         "Inno Setup"),
        ("installer unknown key", "installer.po", 'msgctxt "inno_nope"\nmsgid "x"\nmsgstr "a"\n', True,
         "unknown key inno_nope"),
        ("store too long", "store.po", 'msgctxt "store_summary"\nmsgid "x"\nmsgstr "' + "a" * 36 + '"\n', True,
         "36 characters, max-length 35"),
        ("store placeholder", "store.po", 'msgctxt "store_releaseNote"\nmsgid "x"\nmsgstr "Wersja {version}"\n', True,
         "drops placeholders ['changes']"),
        ("store good", "store.po", 'msgctxt "store_summary"\nmsgid "x"\nmsgstr "Strzelanka z góry dla wielu graczy"\n',
         False, "ok: translations"),
    ]
    for case, name, po, should_fail, want in cases:
        r = check(scratch, fixture(scratch, name, po))
        expect(case, (r.returncode != 0) == should_fail and want in r.stdout, r.stdout)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
