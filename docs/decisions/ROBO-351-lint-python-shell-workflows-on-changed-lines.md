# ROBO-351: Lint Python, shell and workflow files on changed lines, with one set of pins

- Status: Accepted
- Date: 2026-12-24
- Affects: `tools/lint-changed.py`, `.pre-commit-config.yaml`, `.github/workflows/hygiene.yml` (`lint`), [docs/build/README.md](../build/README.md); extends [ADR 0045](0045-cpp-lint-pre-commit-on-changed-lines.md); ROBO-351

## Context
- Nothing linted 75 Python files, 21 shell scripts and hooks and 17 workflows, which hold the review gate, merge tiers and deploys.
- Existing files have about 20 findings at the rules below, mostly in workflow `run:` scripts. The owner wants changed lines checked only (2026-12-24), as ADR 0045 does for C++.

## Decision
The pre-commit hook `lint-changed-lines` runs `tools/lint-changed.py`, which runs ruff, shellcheck and actionlint and keeps the findings on added or edited lines. CI's `lint` job runs the same hook on the PR's diff, so `.pre-commit-config.yaml` holds the only pins.

## Consequences
- Rules are limited to likely bugs: ruff `E9`, `F` and `PLE`; shellcheck severity `warning` and up. No style rules.
- An error that stops a file from parsing counts on any line of a changed file. In shellcheck that is an error-level SC1xxx.
- In a workflow script, a finding that actionlint gives no script line for (an untrusted `${{ }}` expression, or anything in a folded `run: >`) counts when any line of that script changed.
- A finding that a change causes on a line it doesn't touch is missed, e.g. an import left unused after its last use is deleted.
- shellcheck and actionlint come from the `shellcheck-py` and `actionlint-py` PyPI packages, which carry the upstream binaries. Their fourth version number, the packaging revision, floats: written out, gitleaks takes the version for a public IPv4 address, and loosening the secret scan for it isn't worth it. The linter versions themselves are fixed. Dependabot doesn't update these pins.
- Rejected: whole changed files (a one-line edit would have to fix old findings); three separate upstream hooks (they check whole files, and CI would need its own pins).
