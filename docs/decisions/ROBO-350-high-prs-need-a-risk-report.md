# ROBO-350: The review gate requires a Risk report on every HIGH PR

- Status: Accepted
- Date: 2026-12-24
- Affects: `tools/check-review-record.py`, [REVIEW.md](../../REVIEW.md) section 5, `.claude/skills/rv2-code-review/SKILL.md`; amends [ADR 0047](0047-two-axis-review-replaces-thermo-nuclear.md) (listed paths added Risk) and [ADR 0059](0059-slim-review-docs-gate-only-incremental-rounds.md); ROBO-350

## Context
- ADR 0060 and AGENTS.md say a HIGH PR needs the Risk worker. The gate asked for its report only on wire and credentials paths.
- Three of ten HIGH PRs checked on 2026-12-16 (#236, #242, #248) merged without one.

## Decision
The gate takes the tier from `tools/merge-risk.py` and fails a ready HIGH PR without a `### Risk` raw report. This includes docs-tier PRs that are HIGH (for example over 600 added lines): Risk is then their only worker.

## Consequences
- One more worker run on `[GUI]`, guard-file, packaging and large PRs. An error in `merge-risk.py` counts as HIGH, so it asks for Risk too.
- Rejected: exempting docs-tier PRs (the rule would read "HIGH, except"); widening the path list in `check-review-record.py` (two lists that drift apart, as they did).
