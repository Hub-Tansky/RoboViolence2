# ROBO-446: The agent guard checks the worktree a session works in

- Status: Accepted
- Date: 2026-12-28
- Affects: `.claude/hooks/guard.py`; ROBO-446, ROBO-443, amends [ADR ROBO-256](ROBO-256-claude-code-guard-hooks.md) and [ADR ROBO-257](ROBO-257-report-guard-files-changed-through-bash.md)

## Context
- No hook runs in a cloud project thread. The [docs](https://code.claude.com/docs/en/claude-projects.md#what-threads-pick-up-from-your-repositories) say so for a repository's hooks. For the managed settings that `tools/cloud-setup.sh` writes it was seen in two threads on 2026-12-28: a command with `--no-verify` ran, and `sed -i` on `REVIEW.md` gave no warning. This replaces ADR ROBO-256's statement that managed settings give cloud sessions the hook.
- New threads start on the owner's Mac (owner, 2026-12-28), each in its own git worktree. The hook runs from the checkout the session started in ([docs](https://code.claude.com/docs/en/hooks.md)) and checked guard files only there.

## Decision
`guard.py` takes the worktree that holds the edited file, or the Bash command's `cwd`, from `git worktree list` and checks guard files there too.

## Consequences
- After a change to the guard, pull in the checkout sessions start in: its `guard.py` runs for every worktree.
- Still not seen (narrows "other checkouts" in ADR ROBO-257): a Bash command that changes a guard file in a third checkout.
- In cloud project threads only the git hooks, the CI review gate and the owner's "merge" on HIGH pull requests protect guard files.
