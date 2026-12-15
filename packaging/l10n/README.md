# Installer and store texts

English sources and translations of the texts outside the game ([ADR ROBO-320](../../docs/decisions/ROBO-320-installer-and-store-texts.md)). Same PO rules as the game's [`content/languages`](../../content/languages/README.md); `tools/lang-check.py` checks both.

| File | Holds |
|---|---|
| `installer.pot` | Windows installer texts (`{cm:...}` in `packaging/windows/roboviolence2.iss`), the `.desktop` comment, the `.deb` summary |
| `store.pot` | Store and website texts; `#, max-length:N` is a hard limit |
| `<ll>/installer.po`, `<ll>/store.po` | Translations, `ll` or `ll_CC` as in `content/languages` |

- A new installer language needs an Inno Setup translation: `INNO_LANGUAGES` in `packaging/l10n.py` maps the code to it; the build fails without one.
- After changing `installer.pot` or an `installer.po`, run `python3 packaging/l10n.py` and commit the rewritten `packaging/linux/roboviolence2.desktop`.
- Installer texts: no `{`, `}`, `%` or line breaks.
- Machine translation: `tools/lang-translate.py <ll> --catalog installer` (or `store`), as for the game ([content/languages](../../content/languages/README.md#machine-translation-robo-321)). A `#, fuzzy` text ships as English.
