# ROBO-356: owner-accepted translations and vendored Romanian wizard

- Status: Accepted
- Date: 2026-12-17
- Affects: [ROBO-321](ROBO-321-machine-translation-first.md) (spot check before shipping), [ROBO-319](ROBO-319-pseudo-locale-and-label-fit.md) (text-fit test), [ROBO-320](ROBO-320-installer-and-store-texts.md) (Inno languages)

## Context
- Owner decision 2026-12-17: ship de, es, it, fr, pt_BR, nl, sv, hu, cs, sk, ro, tr (game, installer and store catalogs) as finished machine translations, including 21 entries the run had left fuzzy (20 width overruns, one pt_BR register note). 19 of the overruns are boxed labels `box_fit` measures; the 20th is Romanian `Returnări` in the CTF scoreboard column, which no test measures yet (ROBO-335). No native speaker, screenshot or playtest check was done.
- ROBO-321's lang-check gate passes a machine translation only with `X-Spot-Check`; `box_fit` fails every overrun. Faking a spot check or deleting the gate would hide what was and wasn't checked.
- Inno Setup bundles no Romanian wizard translation; ROBO-320 stops the build for such a language.

## Decision
- `X-Owner-Acceptance: <name>, <date>; <scope>` in a PO header passes the gate in place of `X-Spot-Check`. The headers keep `X-Machine-Translation` and add `X-Translation-Status: accepted-final`. `tools/lang-translate.py` drops all three acceptance headers on new machine text, as it drops `X-Spot-Check`.
- `box_fit --accepted tests/data/box-fit-accepted.po`: one entry per accepted overrun, msgctxt `<catalog> <key>`, msgid the accepted text. Only that exact text passes; any other overrun, a changed text and an entry that matches nothing fail (`box_fit_stale` proves the last two). Fixing them is ROBO-357 (GUI).
- `INNO_LOCAL_LANGUAGES` in `packaging/l10n.py` maps a language to a vendored wizard file. Romanian uses `packaging/windows/Romanian.isl`, the upstream unofficial 6.1.0+ translation (source and conversion in [packaging/l10n](../../packaging/l10n/README.md)), licence beside it. Owner approved 2026-12-16.

## Consequences
- 12 languages ship without native review; players may see stiff wording. In game, accepted overruns shrink to 80 % and then cut with an ellipsis (ROBO-319); the editor `File` menu is cut in several languages until ROBO-357.
- Wizard messages newer than Inno 6.1.0 show in English in the Romanian installer.
- Rejected: a fake `X-Spot-Check` (claims a check that didn't happen); `fuzzy` on overruns (ships English for owner-accepted text); a global width tolerance (hides new overruns).
