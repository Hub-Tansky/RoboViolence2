# ROBO-318: translation kit for a model translator

- Status: Accepted
- Date: 2026-12-11
- Affects: [ROBO-317](ROBO-317-en-pot-source-plurals-placeholders-tags.md) (`#.` and `#,` lines in `en.pot`)

## Context
- Translations come from an LLM first (owner, 2026-12-10). A model translating a bare key list can't see where a text is drawn, how wide its box is or which words are fixed terms.
- The new GUI draws every label through `ui::kit::text` (`game/src/UiKit.cpp`); buttons, tabs, fields and chips have fixed widths from the 600-high grid (ROBO-305).

## Decision
- Every `en.pot` key has a `#.` context comment; `tools/lang-check.py` fails on a key without one.
- Box widths come from the running client, not from a second copy of the layout: while the `screenshot` command runs, `ui::kit::text` records each drawn text with its box (`ui::kit::startTextTrace`), and the screenshot gets a `<name>.texts.tsv` beside it.
- `tools/lang-kit.py` runs the English screenshot goldens plus `tests/lang-kit/*.txt` with the trace on, matches drawn text to keys (case ignored, placeholders as wildcards, wrapped lines by substring) and writes `#. box:` plus `#, max-length:N, max-size:B` (narrowest box) into `en.pot` and the key-to-screen map `content/languages/screens.tsv`. It is run by hand after GUI changes; its output is committed.
- `content/languages/glossary.csv` (term, part of speech, do-not-translate, notes, one column per language) and `STYLE.md`, written as the model's system prompt. They ship in `main/languages/` with the PO files, for community translators.

## Consequences
- `max-length` is an estimate from English letter widths; ROBO-319's per-language text-fit test is the real check.
- Keys drawn only on screens no script reaches (spawned HUD, dialogs, votes) or by legacy `CControl` pages have no limit and no screen (ROBO-333). A text two keys share gets no limit, since the box belongs to one of them.
- Rejected: computing widths from the layout code in Python (duplicates the grid, drifts); committing the kit screenshots (regenerated, ~10 MB).
