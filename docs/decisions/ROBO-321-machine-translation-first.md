# ROBO-321: machine translation first

- Status: Accepted
- Date: 2026-12-11
- Affects: [ROBO-318](ROBO-318-translation-kit.md) (kit), [ROBO-319](ROBO-319-pseudo-locale-and-label-fit.md) (text fit), [ROBO-320](ROBO-320-installer-and-store-texts.md) (packaging catalogs), [ADR 0011](0011-gettext-po-translations.md) (PO)

## Context
- Owner decision 2026-12-10: translations come from an LLM first, not from an agency or a translation platform; a native speaker spot-checks before a language ships.
- The kit (ROBO-318) gives each key a context comment, box limit, screenshot and glossary; STYLE.md is written as the model's system prompt.

## Decision
- `tools/lang-translate.py <ll>` runs `msgmerge --no-fuzzy-matching` on `<ll>.po` and sends only keys without text, with a changed English (msgmerge drops the old entry) or marked `#, fuzzy`. No separate translation memory: the committed PO and its git history are it.
- One request per screen (`screens.tsv`, each key with the screen that shows most pending keys; 40 keys at most), keys on no screen in plain batches. STYLE.md is the system prompt; the message holds the glossary's `<ll>` column, the screenshot and each key's English, context, `max_length`, placeholders and plural count.
- Claude through the official `anthropic` SDK, imported only when a request is sent: structured JSON output, adaptive thinking, server-side refusal fallback. `CONFIG`, one line in the script, sets model (`claude-opus-5-5`), review model, effort and output limit. The SDK reads the key from `ANTHROPIC_API_KEY` or an `ant auth login` profile.
- Each answer passes lang-check's rules (placeholders, colour tags, plural count, font letters; packaging: hard `max-length`, no Inno codes) and, with `--box-fit`, the `test_box_fit` binary; without it `max_length` or the English length, whichever is longer. Failures go back with their error at most twice.
- A second request per 80 texts back-translates without the English and flags meaning or tone drift.
- What still fails and what is flagged is written `#, fuzzy`. The game (`lang::parsePo`), `packaging/l10n.py`, lang-check and `test_box_fit` treat a fuzzy entry as untranslated: English shows. A report in `build/lang-translate/` lists both.
- The PO gets `X-Machine-Translation: <model>, <date>` and loses `X-Spot-Check`. lang-check fails a PO with the first and without the second, so machine text cannot merge before the native speaker's check (README, Ship a language). `tools/lang-kit.py --language <po>` shoots the kit screens in that language for the check.
- `--catalog installer|store` translates the ROBO-320 catalogs the same way, without screens.
- ROBO-339: `--via claude-code` sends each request through `claude -p` (a Claude subscription, no API key): `--json-schema`, `--model` and `--effort` from `CONFIG`, the style guide as `--system-prompt-file`, run in a scratch folder holding only the screenshot, `Read` as the only tool, `--strict-mcp-config`, `--no-session-persistence`. A failed call (usage limit, not signed in) fails that batch like a refusal.

## Consequences
- Running it costs API tokens; tests use a fake model and never call the API. `--dry-run` shows the batches first.
- Any new machine text, even one key, clears `X-Spot-Check`; the report's key list keeps the next check small.
- Test `lang_translate` needs `msgmerge` and is skipped (exit 77) where gettext is missing.
- Rejected: fuzzy matching in msgmerge (guesses a different key's text); one request per key (no screen context, many calls); trusting the model's own check (the back-translation runs without the English).
