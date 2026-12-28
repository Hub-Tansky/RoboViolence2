# Languages

The game's strings. Format and fallback: [ADR 0011](../../docs/decisions/0011-gettext-po-translations.md).

| File | Role |
|---|---|
| `en.pot` | English, the source and per-key fallback; edit it by hand ([ADR ROBO-317](../../docs/decisions/ROBO-317-en-pot-source-plurals-placeholders-tags.md)) |
| `<ll>.po`, `<ll>_<CC>.po` | Translations (gettext PO, UTF-8) |
| `glossary.csv` | Fixed terms: term, part of speech, do-not-translate, notes, then one column per language |
| `STYLE.md` | The translation brief, written as the system prompt of the translating model |
| `screens.tsv` | Key, then the screens that show it; written by `tools/lang-kit.py` |

`tools/lang-translate.py` writes the translations with Claude (below).

## Text rules (en.pot and every translation)

- Placeholders are named: `{player} joined the game`. A translation may move them but must keep every one and add none.
- Colours are tags: `{blue} {green} {cyan} {red} {pink} {orange} {grey} {yellow}`, `{reset}` back to white. Keep the same tags; `\x` escapes (the old format) make the whole file fail to load: rewrite them as tags.
- Plurals: `msgid_plural` in `en.pot`; a translation sets `Plural-Forms` in its header and fills `msgstr[0]` to `msgstr[n-1]` in that order. `{n}` is the count.
- No sentences built from pieces and no gendered wording about players (`{oldName} is now {newName}`, not "changed his name").
- In code: `lang::tr("lang_x")`, `lang::format(text, {{"player", name}})`, `lang::trn("lang_x", count)` (`game/src/Lang.h`).

## Adding a string (ROBO-021)

- Every text a player sees in menus, HUD, editor, dialogs, weapon, skin and theme names is a key in `en.pot`. `tools/lang-literals.py` (CI `hygiene`) fails on a text-like literal in `game/src` that is not in `tools/lang-literals-allow.txt`, the list of literals players never see (console, logs, config and protocol strings, key names, default player names, hidden BV2 account pages). It skips single lower-case words (placeholder names, icon ids), so a one-word lower-case label still needs care.
- New keys: `lang_<area>_<name>` (`lang_options_resolution`), with a `#.` comment above `msgctxt`: screen, widget and what each placeholder holds. Keys without an area are BV2's.
- `lang_hud_` and `lang_scoreboard_` texts use the legacy font: `test_text_fit` holds them to 120 % of their `babo.tga` width.
- Pass translated text to `CString` as `CString("%s", text)`, never as the format (ADR 0021).
- Text the server sends to players: a `lang_server_*` key sent with `Server::sendText` (`game/src/Server.h`); each client shows its own language, or the English the server carries for a key it lacks (ADR ROBO-322). Console and admin output stay English.
- Upper-case labels go through `bv2::upperFontText` so Polish and Czech letters are upper-cased too.
- Screenshot goldens `tests/golden/pl-*` run on the test Polish `tests/data/pl.po`; add a string there when a pl-* screen shows it.

## Translation kit (ROBO-318)

What a translator, human or model, gets with `en.pot` ([ADR ROBO-318](../../docs/decisions/ROBO-318-translation-kit.md)):

- A `#.` comment on every key: screen, widget, what each placeholder holds. `tools/lang-check.py` fails on a key without one.
- For each key drawn in a fixed box (button, tab, field, chip): `#. box: B px, font S px F` (F the font id, `title`, `body`, ..., then `upper` when drawn upper-cased) and `#, max-length:N, max-size:B`. N is the drawn English length scaled by box width / drawn width, from the narrowest box the key shows in (1080p pixels).
- Screenshots: one per menu screen and HUD state, from the English screenshot goldens and `tests/lang-kit/*.txt`; `screens.tsv` maps each key to them.
- `glossary.csv` and `STYLE.md`. Pass STYLE.md as the system prompt, the glossary row set and the screenshots as context.

Refresh the limits, the map and the screenshots after a GUI change (on Linux it needs Xvfb, as the goldens do; `<bv2>` is `$PWD/build/<preset>/runtime/bv2`, on macOS `$PWD/build/<preset>/runtime/bv2.app/Contents/MacOS/bv2`):

```sh
python3 -B tools/lang-kit.py <bv2> /tmp/kit --write
```

On macOS keep the game window in front while it runs. It rewrites the `box`/`max-length` lines in `en.pot` and `screens.tsv`, and leaves the screenshots in `/tmp/kit/screens/<name>.png`. Commit the first two. A new screen or HUD state: add a script to `tests/lang-kit/` that ends with `screenshot kit-<name>`. The client's `screenshot` command writes `<name>.texts.tsv` next to the picture: each drawn text with its box (`game/src/UiKit.h` `startTextTrace`).

## Pseudo-locale and text fit (ROBO-319)

- `tests/data/qps.po` is the pseudo-locale: every text in `[brackets]`, about 40 % longer, with accented letters the font has. Regenerate it with `python3 tools/lang-pseudo.py` after any `en.pot` change (test `lang_pseudo` fails otherwise). Try it with `languageFile "<repo>/tests/data/qps.po"`: text without brackets is hard-coded, a missing `]` is cut. Goldens `qps-options`, `qps-host`.
- Labels of buttons, tabs, chips and cycle fields fit their box (owner, 2026-12-10): smaller down to 80 % of the size, then cut with `...`; a cut label under the mouse shows its full text as the tooltip (`game/src/UiKit.cpp` `fitText`). Other text has no box yet (ROBO-335).
- Test `box_fit` (`tests/test_box_fit.cpp`) measures every boxed key (`#. box:`) in English and in each `content/languages/*.po` with the interface fonts (Teko, Barlow Semi Condensed) and fails on any text wider than its box, even though the game would shrink or cut it.

## Machine translation (ROBO-321)

Translations are machine-made first ([ADR ROBO-321](../../docs/decisions/ROBO-321-machine-translation-first.md)). Needs gettext (`msgmerge`) and either an API key or Claude Code:

- API: `pip install anthropic` and a key in `ANTHROPIC_API_KEY` (or `ant auth login`); never put the key in the repo.
- Claude subscription, no key: add `--via claude-code` ([ADR ROBO-339](../../docs/decisions/ROBO-339-translate-through-claude-code.md)). Each batch runs `claude -p` (Claude Code signed in with your plan) with the same prompt, screenshot and JSON schema; it counts against the plan's usage limits, and a batch that hits the limit stays untranslated (rerun later: only missing keys go again).

```sh
python3 -B tools/lang-kit.py <bv2> build/lang-kit --art-pack build/<preset>/runtime/packs/robo_art   # screenshots for the model
python3 -B tools/lang-translate.py pl --box-fit build/<preset>/runtime/test_box_fit   # --dry-run: batches only
python3 -B tools/lang-translate.py pl --catalog installer                           # and store: packaging/l10n
```

- Only new, changed and `#, fuzzy` keys are sent (a fuzzy text is replaced, so delete `fuzzy` from a text you fixed); the committed `<ll>.po` is the translation memory. Model, review model, effort and output limit: `CONFIG` in `tools/lang-translate.py`.
- A text that still fails the checks after two retries, or that the back-translation flags, is written `#, fuzzy`: the game and the installer show English for it. The report (`build/lang-translate/<ll>-<catalog>-report.md`) lists both. Fix or accept the text, then delete `fuzzy`.
- The PO gets `X-Machine-Translation` and loses `X-Spot-Check`, so `tools/lang-check.py` fails it until the spot check below.

## Ship a language

A native speaker checks a machine translation before it ships (first: Polish):

1. Screens in the language and in the pseudo-locale: `tools/lang-kit.py <bv2> build/lang-kit-pl --language content/languages/pl.po --art-pack build/<preset>/runtime/packs/robo_art`, and the same with `tests/data/qps.po` (text without brackets is hard-coded). Without `--art-pack` the screens use the base pack's pixel font, which draws `ł` as `l` (Glyph limit below).
2. The speaker reads every screen and the report's drift list, fixes texts in the PO, and plays one match (kill feed, banners, server messages).
3. Record it in the PO header: `"X-Spot-Check: <name>, <YYYY-MM-DD>, screens and qps pass\n"`, and list what changed in the PR.

Or the owner accepts it unchecked ([ADR ROBO-356](../../docs/decisions/ROBO-356-owner-accepted-translations.md)): `"X-Owner-Acceptance: <name>, <YYYY-MM-DD>; <scope>\n"` in the header, and each accepted `box_fit` overrun as an entry in `tests/data/box-fit-accepted.po`.

## Add a language by hand

1. Copy `en.pot` to `<ll>.po` (ISO 639-1, e.g. `pl.po`), or `<ll>_<CC>.po` for a regional variant (`pt_BR.po`).
2. Translate in [Poedit](https://poedit.net/) or Weblate: fill each `msgstr`. Leave `msgctxt` (the key) and `msgid` (the English) unchanged. An empty `msgstr` or a `#, fuzzy` entry shows the English text.
3. Translate the installer and store texts too: [`packaging/l10n`](../../packaging/l10n/README.md).
4. Run `python3 tools/lang-check.py` and the `box_fit` test (`ctest -R box_fit`). lang-check rejects invalid PO, unknown keys, changed placeholders, tags or plural forms, warns about characters the font lacks, and lists untranslated keys.

## How the game picks a language

- `languageFile ""` (the default): the OS languages in preference order; for each, `<ll>_<CC>.po` then `<ll>.po`; English if none matches. An English locale (`en`, `en_*`) earlier in the list picks English (`en.pot`) and ends the search; a regional English PO needs `languageFile`.
- Options > Video & audio > Language: "System default" (`languageFile ""`), then English (`main/languages/en.pot`) and each `.po` under its own `lang_options_languageName`; a click applies it at once (the menus are rebuilt).
- `languageFile "main/languages/<file>.po"` in the config wins when it loads. A saved `.lang` path (the old format) counts as `""` and is saved back empty (PNS-47). A leading `~/` is the home folder. A file that is missing or invalid also counts as `""` and is saved back empty, with a console warning (ROBO-336).
- Every key or plural form missing from the chosen file shows in English.
- The files are read from the package's `main/languages/`, then from the data root's; for the same name the package wins ([ADR 0016](../../docs/decisions/0016-player-data-lookup-and-package-content.md)).

## Glyph limit

Text is one byte per letter ([ADR 0067](../../docs/decisions/0067-font-bytes-and-ttf-baking.md)). Beyond ASCII the font has 128 letters, listed in `engine/zeven/include/FontCodes.h`:
- BV2's 32 Latin-1 letters `Ç ü é â ä à å ç ê ë è ï î ì Ä Å É æ Æ ô ö ò û ù ÿ Ö Ü ø £ Ø × ª`;
- 96 more: the missing Latin-1 letters (`á í ó ú ý ñ ã õ ß` and capitals) and the letters of Polish, Czech, Slovak, Hungarian, Romanian (`Ș ș Ț ț` draw as `Ş ş Ţ ţ`), Turkish, Croatian, Latvian and Lithuanian.

The original `babo.tga` font has glyphs only for the first 32, so it draws the plain letter for the 96 (`ł` as `l`); a TTF font draws them all. Any other character (for example Cyrillic) shows as `?`, and the OS-language default skips a PO that uses one; setting `languageFile` by hand still loads it.
