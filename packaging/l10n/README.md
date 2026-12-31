# Installer and store texts

English sources and translations of the texts outside the game ([ADR ROBO-320](../../docs/decisions/ROBO-320-installer-and-store-texts.md)). Same PO rules as the game's [`content/languages`](../../content/languages/README.md); `tools/lang-check.py` checks both.

| File | Holds |
|---|---|
| `installer.pot` | The `.desktop` comment, the `.deb` summary; also the Windows installer's own texts (`{cm:...}` in `packaging/windows/roboviolence2.iss`), none today (ADR ROBO-155) |
| `store.pot` | Store and website texts, among them the Linux store page (`packaging/linux/*.metainfo.xml`) and the Microsoft Store package's description (`packaging/make_msix.py`); `#, max-length:N` is a hard limit |
| `<ll>/installer.po`, `<ll>/store.po` | Translations, `ll` or `ll_CC` as in `content/languages` |

- A new installer language needs an Inno Setup translation: `INNO_LANGUAGES` in `packaging/l10n.py` maps bundled translations, `INNO_LOCAL_LANGUAGES` maps vendored files; the build fails without one.
- Romanian uses `packaging/windows/Romanian.isl` through `INNO_LOCAL_LANGUAGES`: the [upstream unofficial translation](https://github.com/jrsoftware/issrc/blob/main/Files/Languages/Unofficial/Romanian.isl) by Alexandru Bogdan Munteanu, converted from Windows-1250 to UTF-8, with `LanguageCodePage` removed for Unicode Inno Setup; `write_inno` copies it with the BOM Inno Setup needs. Newer wizard messages absent from this 6.1.0 translation fall back to Inno Setup's English defaults.
- After changing a `.pot` or `.po`, run `python3 packaging/l10n.py` and commit the rewritten `.desktop` and `.metainfo.xml` in `packaging/linux/`.
- Installer texts: no `{`, `}`, `%` or line breaks.
- Machine translation: `tools/lang-translate.py <ll> --catalog installer` (or `store`), as for the game ([content/languages](../../content/languages/README.md#machine-translation-robo-321)). A `#, fuzzy` text ships as English.
