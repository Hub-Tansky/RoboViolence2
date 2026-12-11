# ROBO-317: en.pot is the English source; plurals, named placeholders and colour tags

- Status: Accepted
- Date: 2026-12-10
- Affects: [0011](0011-gettext-po-translations.md) (en.lang source, printf conversions in order); removes the `.lang` row of `AGENTS.md` "Deprecated, to be removed"

## Context
- Translations will come from an LLM first (owner, 2026-12-10). Raw colour bytes (`\x1`-`\x9`) and printf conversions in a fixed order are easy for a model to break, and one `msgstr` per key can't say "1 kill / 5 kills" in Polish (CLDR one, few, many).
- `en.lang` (`key<TAB>text`) has no room for plural forms, `#.` context comments or `#,` flags (ROBO-318), so `en.pot` was a generated copy with nothing more in it.

## Decision
- `content/languages/en.pot` is the hand-edited English source; `en.lang`, its loader and `tools/lang-to-pot.py` are removed. The game reads English from the `msgid` (and `msgid_plural`) of `en.pot`, then the chosen `.po` over it. A saved `languageFile` ending in `.lang` means the OS language.
- Placeholders are named, `{player}`; a translation may reorder them but must keep the same set, or English shows. Call sites fill them with `lang::format`.
- Colour codes are tags `{blue} {green} {cyan} {red} {pink} {orange} {grey} {reset} {yellow}` (bytes 1-9; `{reset}` is white). The loader turns them into bytes; `\x` escapes are rejected. `tools/lang-check.py` compares tag counts per text.
- Plurals: `msgid_plural` and `msgstr[n]`, form picked by the PO's `Plural-Forms` expression (a small C-expression evaluator, `lang::pluralIndex`); a missing or bad form shows that count's English form. Call sites use `lang::trn(key, n)`, which fills `{n}`.
- New keys are read with `lang::tr("lang_x")` from the current catalog; the `GameVar` `lang_*` members stay for the existing keys.

## Consequences
- `en.pot` has no generator and no out-of-date check; `lang-check.py` validates it instead.
- A text containing `{word}` for a non-placeholder needs rewording.
- Rejected: positional `%1$s` (MSVC's printf lacks it; names tell a translator what the value is); keeping `en.lang` plus a sidecar for comments and plurals (two files per key); CLDR rules in code instead of `Plural-Forms` (Poedit and Weblate write the header).
