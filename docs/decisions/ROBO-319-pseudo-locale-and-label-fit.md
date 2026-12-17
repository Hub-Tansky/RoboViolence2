# ROBO-319: pseudo-locale, label fit rule and per-box text-fit test

- Status: Accepted (accepted overruns: ROBO-356)
- Date: 2026-12-11
- Affects: [ROBO-318](ROBO-318-translation-kit.md) (trace gains a face column; `#. box:` names the font)

## Context
- Translations grow 30-300 % over English. Before ROBO-319 only English was checked, against babo.tga widths (`test_text_fit`, ROBO-265); a translation overflowing a button passed CI, and no screen showed which text was hard-coded.
- Owner, 2026-12-10: an overflowing label shrinks to 80 % of its size at most, then is cut with an ellipsis and shows its full text on hover; the text-fit test still fails CI on overflow.

## Decision
- `tools/lang-pseudo.py` writes `tests/data/qps.po` from `en.pot`: accented letters from the font map, about 40 % more length as `~`, `[` `]` around each text; placeholders, tags and escapes untouched. It is a test file, selected by `languageFile`, not listed in the picker, not shipped. Goldens `qps-options` and `qps-host` run it; test `lang_pseudo` keeps it current.
- `ui::kit::fitText` applies the rule to buttons, tabs, chips and cycle fields; text and number fields hold player input and are not cut. A hovered cut label hands its text to `CMenuManager::renderTooltip` unless the control has its own tooltip.
- The text trace records a fitted label's full width and size and its font id; `tools/lang-kit.py` writes `#. box: B px, font S px <font id>[ upper]`.
- `tests/test_box_fit.cpp` bakes the interface fonts (Teko and Barlow Semi Condensed subsets in `tests/data/`, the art pack's files cut to the font byte range) and checks every boxed key in English and each `content/languages/*.po`. `box_fit_qps` must find overflow in the pseudo-locale.

## Consequences
- Only boxed labels are checked and fitted; checkbox rows, hints and the scoreboard are ROBO-335.
- Box widths come from the goldens, which run without the art pack; the boxes are layout, so the fonts used there don't matter.
- Rejected: shipping `qps.po` in `content/languages` (players would see it in the picker); fitting text fields (would cut what the player types).
