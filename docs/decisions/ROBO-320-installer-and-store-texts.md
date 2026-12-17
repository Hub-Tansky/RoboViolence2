# ROBO-320: installer and store texts as PO catalogs

- Status: Accepted (vendored Romanian wizard: ROBO-356)
- Date: 2026-12-11
- Affects: [ADR 0020](0020-package-and-release-format.md) (packaging), [ROBO-317](ROBO-317-en-pot-source-plurals-placeholders-tags.md) (PO rules)

## Context
- Installers were English only: the Inno Setup script had its own texts and no `[Languages]`, the `.desktop` file one `Comment=`. Store and website texts had no source file, so a translation pipeline (ROBO-321) had nothing to translate.
- Inno Setup ships translations of every wizard page (`compiler:Languages\<Name>.isl`); only the script's own texts need translating.

## Decision
- `packaging/l10n/installer.pot` and `store.pot` are hand-edited English sources, same PO rules as `en.pot` (key in `msgctxt`, `#.` context on every key). Translations: `packaging/l10n/<ll>/installer.po`, `<ll>/store.po`. Not shipped in `main/`: the game never reads them.
- `tools/lang-check.py` checks them like the game's catalogs, and also enforces `#, max-length:N` (store limits are hard; the game's limits only guide). Installer texts may not hold `{`, `}`, `%` or a line break: Inno Setup and `.desktop` files read them as codes.
- `packaging/l10n.py write_inno` (called by `make-package.py`) writes one `<ll>.isl` with `[CustomMessages]`, untranslated keys in English, and a `[Languages]` include: English first, then each language with its bundled Inno translation. `ShowLanguageDialog=auto` picks the OS language. A language Inno has no translation for stops the build.
- The `.desktop` file is committed with `Comment[ll]=` lines; `python3 packaging/l10n.py` rewrites them and test `installer_l10n` fails when it is stale. `Name` stays untranslated (the game's name is do-not-translate).
- The `.deb` summary comes from `installer.pot`; Debian has no per-language package text, so only English ships.
- macOS: no change; the app name isn't translated, so no `InfoPlist.strings`.
- Store limits are the strictest store that shows the field: summary 35 (Flathub quality guidelines), short 300 (Steam), long 10,000 and features 200 (Microsoft Store), release note 2,000 (Discord).

## Consequences
- No translation ships yet: the installer has one language until ROBO-321 adds `<ll>/installer.po` files.
- The licence and notice page (`InfoBeforeFile`) stays English in every language: GPL and art licence texts are legal texts, and an unofficial translation would not bind.
- The uninstall shortcut uses Inno's `{cm:UninstallProgram,...}`, so it is translated with the wizard.
- Rejected: generating the `.desktop` file at install time (a plain `cmake --install` would miss it); one `.po` per language for game and installer together (the game would load installer keys, and the kit's screens don't apply).
