# ROBO-339: translate through Claude Code

- Status: Accepted
- Date: 2026-12-15
- Affects: [ROBO-321](ROBO-321-machine-translation-first.md) (machine translation), adds a second way to call the model

## Context
- The owner has Claude and ChatGPT subscriptions, no API key. `tools/lang-translate.py` (ROBO-321) needed API credits.
- Claude Code runs on a Claude subscription; `claude -p` takes a prompt on stdin and returns structured JSON with `--json-schema`.

## Decision
- `--via claude-code` sends each ROBO-321 request through `claude -p` instead of the anthropic SDK. Same text, style guide (`--system-prompt-file`), JSON schema, `--model` and `--effort` from `CONFIG`.
- Each call runs in a scratch folder holding only the screenshot (`screen.png`), with `Read` as its only tool and `--restricted` (file tools confined to that folder), `--safe-mode` (no CLAUDE.md, skills, hooks or plugins), `--strict-mcp-config` and `--no-session-persistence`. Not `--bare`: it skips the keychain, so subscription sign-in fails.
- The answer is the result's `structured_output` (else `result` parsed as JSON). Any failure (usage limit, not signed in, missing `claude`, timeout, bad output) fails that batch like an API refusal: its keys stay untranslated and the report names the reason.

## Consequences
- No key and no API bill; the run counts against the plan's usage limits and is slower. A batch that hits a limit stays empty; a later run sends only the missing keys.
- Tested with a stub `claude`; the real CLI was not run in CI.
- Rejected: `--bare` (no subscription auth); an `--allowedTools Read` rule (it pre-approves reads anywhere); other vendors' CLIs (the kit and prompts are written for Claude).
