# ROBO-021: language picker, every visible string in en.pot, hard-coded text check

- Status: Accepted
- Date: 2026-12-10
- Affects: [ROBO-317](ROBO-317-en-pot-source-plurals-placeholders-tags.md) (keys read with `lang::tr`), [0010](0010-bv2-asset-compat-and-gui-freeze.md) (GUI change approved in the item, `gui: true`)

## Context
- About 1,000 string literals in `game/src`, most from the new GUI (ROBO-263), so a translation changed only BV2's 155 keys.
- Translations come from an LLM (ROBO-318, ROBO-321): each key needs context, and nothing should slip back into code.

## Decision
- Picker: a click-to-cycle field under Resolution in Options > Video & audio (owner 2026-12-10). The language applies at once: when `languageFile` differs from the one the menus were built with (the picker or `set languageFile`), `Scene::update` reloads the catalog and rebuilds every menu panel (`Scene::rebuildMenu`), because panels copy their texts when built. A language lists under its own `lang_options_languageName`.
- Keys moved by ROBO-021 are `lang_<area>_<name>` with a `#.` comment (screen, widget, placeholders). Static tables (editor tools, host options, skin faces, map looks) hold keys and translate where they draw.
- Out of scope, listed in `tools/lang-literals-allow.txt`: console and log output, config, command and protocol strings, key and mouse button names (they name physical keys), default player and bot names and quick-message defaults (players edit them), the hidden BV2 account, clan and friends pages, startup error boxes. Server messages become ids in ROBO-322.
- `tools/lang-literals.py` (run by `tools/check-hygiene.py`) fails on a text-like literal not in the allow-list, and on an allow-list line no longer in the source.
- Upper-case labels use `bv2::upperFontText` (`FontCodes.h`), which upper-cases Latin-1 and Latin Extended-A letters, not only ASCII.
- `test_text_fit`'s 20 % budget over `babo.tga` applies to BV2 keys and `lang_hud_`/`lang_scoreboard_` keys (legacy font); the other new keys are laid out for UiKit, and ROBO-319 checks them per box.
- Screenshot goldens `pl-main-menu`, `pl-options`, `pl-scoreboard`, `pl-editor` run on `tests/data/pl.po`, a test file that is not shipped.

## Consequences
- A new visible string needs an `en.pot` key, or an allow-list line when players never see it.
- Some Polish texts overflow their boxes in the goldens (editor File buttons, scoreboard headers): ROBO-319's shrink-then-ellipsis rule fixes them.
- Rejected: a restart to apply a language (the owner asked for "applies at once"); scanning for literals with a C++ parser (a regex with comment stripping and an allow-list is enough).
