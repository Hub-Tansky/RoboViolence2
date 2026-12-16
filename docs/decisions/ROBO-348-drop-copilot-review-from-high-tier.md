# ROBO-348: HIGH PRs no longer wait for a Copilot review

- Status: Accepted
- Date: 2026-12-16
- Affects: ADR 0060 (tiered merge), [AGENTS.md](../../AGENTS.md) "Agent rules"; ROBO-348

## Context
- ADR 0060 made HIGH PRs wait for a Copilot review, as a trial to judge after five HIGH PRs.
- The trial never ran: none of about 12 HIGH PRs (#236 to #262) got a Copilot review. No ruleset rule or tool requests one; a request from an agent had no effect.
- HIGH PRs already get the Standards, Spec and Risk workers and the owner's playtest.

## Decision
HIGH PRs need the Risk worker, the owner's playtest and "merge"; no Copilot review (owner, 2026-12-16).

## Consequences
- AGENTS.md no longer names Copilot. The rest of ADR 0060 stands.
- Rejected: turning on the ruleset rule "Automatically request Copilot code review" (needs a paid Copilot plan, and adds a reviewer the gate can't check). To try again, request it with `POST repos/{owner}/{repo}/pulls/{n}/copilot-code-review` and record the trial in a new ADR.
