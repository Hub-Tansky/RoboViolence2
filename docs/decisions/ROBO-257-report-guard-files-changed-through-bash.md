# ROBO-257: The Claude Code hook reports guard files changed through Bash

- Status: Accepted
- Date: 2026-12-28
- Affects: `.claude/hooks/guard.py`, `.claude/settings.json`, `tools/cloud-setup.sh`; ROBO-257, extends [ADR ROBO-256](ROBO-256-claude-code-guard-hooks.md)

## Context
The guard hook asks before Edit and Write on a guard file, but `sed -i`, `>` or `git checkout -- <file>` in Bash passed unseen until the merge gate.

## Decision
`guard.py` saves the `git status` paths before each Bash command and compares them after it (`PostToolUse`, and `PostToolUseFailure`, because a command can change a file and still fail). A guard file that is newly changed goes to the agent on stderr with exit code 2, with the order to stop and ask the owner. An error in the check is reported the same way. `guard.py` exits 10 for "nothing changed", and the hook command in `.claude/settings.json` reports any other exit, so a command that empties or breaks `guard.py`, or restores an older one, is reported too.

## Consequences
- It doesn't run in cloud project threads, see the 2026-12-28 amendment of [ADR ROBO-256](ROBO-256-claude-code-guard-hooks.md).
- On a branch whose `guard.py` is older than this, every Bash command is reported.
- The hook can't undo the command; the merge gate stays the hard stop.
- Not seen: a `guard.py` or `merge-risk.py` rewritten to exit 10, another change to a guard file that was already changed before the command, a change that the same command commits, a background command's later changes, and checkouts other than the one `guard.py` runs from and the worktree the command starts in.
- An error while saving the paths doesn't deny the command, since Bash may be needed to repair the checkout; the check after it then fails and is reported.
