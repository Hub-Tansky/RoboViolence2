# ROBO-480: Keep the backlog in OpenBoard on the owner's Mac

- Status: Accepted
- Date: 2026-12-31
- Affects: [AGENTS.md](../../AGENTS.md) "Work tracking", [REVIEW.md](../../REVIEW.md), `tools/check-review-record.py`, `.claude/skills/rv2-code-review/SKILL.md`, [issue tracker guide](../agents/issue-tracker.md); supersedes [0044](0044-backlog-in-the-rv2-docs-vault.md) and [ROBO-249](ROBO-249-backlog-item-moves-on-merge.md); amends [0047](0047-two-axis-review-replaces-thermo-nuclear.md) (spec source)

## Context
- The owner wants tasks and plans in a board, and the rv2-docs vault as a knowledge base only (2026-12-31).
- [OpenBoard](https://github.com/igorsyrbu/openboard) is a local project manager with a command and an MCP server for agents. Its data is one SQLite file on the owner's Mac.
- The review gate took only a file in rv2-docs as the spec source, and `backlog-move` moved such files after a merge. GitHub Actions can't reach OpenBoard.

## Decision
The backlog is the OpenBoard project with the key `ROBO`. All 467 items kept their numbers in the import. The rules for lanes, labels and claims are in the rv2-docs AGENTS.md, section "Work (OpenBoard)". A review record cites `Spec source: ROBO-NNN openboard sha256:<12 hex>`, the hash of the item's notes. The agent whose PR merged moves the item to Testing or Done.

## Consequences
- `backlog-move.yml`, its tool and its test are removed. A forgotten move shows up in the owner's weekly triage.
- Cloud sessions can't read or move items; the owner gives them the item's text. Their code PRs need the review run on the Mac.
- The hash shows whether the notes changed since the review. It can't bring an older text back; OpenBoard's history and backups can.
- The gate still accepts the rv2-docs form of `Spec source:`. The skill's `Protocol:` line changed, so a record made with the old skill still needs a rerun (REVIEW.md section 5, step 6).
- The release procedure stays in rv2-docs `20-product/releases/`, as 0044 decided.
- OpenBoard prints ids without leading zeros (`ROBO-49`); PRs, records and ADRs keep three digits (`ROBO-049`).
- Rejected: syncing OpenBoard with the Markdown files (two sources of truth).
