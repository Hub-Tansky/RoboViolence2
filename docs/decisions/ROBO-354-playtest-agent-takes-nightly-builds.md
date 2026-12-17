# ROBO-354: The playtest agent also takes green nightly builds

- Status: Accepted
- Date: 2026-12-17
- Affects: `tools/playtest/agent.sh`, `tests/test_playtest_agent.sh`; ROBO-354 (owner 2026-12-17); amends [ADR 0017](0017-playtest-pull-agent.md)

## Context
- From 2026-12-11 to 2026-12-16 every main `push` run of build.yml but one failed outside the macOS package (Docker Hub `toomanyrequests` in deb/package checks, ROBO-355; macOS runner cancels). The agent stayed on a859174.
- The nightly (`schedule`, ROBO-268) builds main's head with the same jobs and artifacts.
- Owner: "Let the agent accept a green nightly too."

## Decision
- `pick_run` accepts successful `push` and `schedule` runs on `main` of `Hub-Tansky/RoboViolence2`. Other events (`pull_request`, `workflow_dispatch`) and other head repositories stay excluded.
- The trust anchor of ADR 0017 holds: GitHub runs `schedule` only on this repo's default branch, from code already merged.
- The agent unsets an exported `BV2_DATA_DIR`: it tests the package as shipped.

## Consequences
- A build is tested at the latest by the next green nightly, even when its push run is red.
- Rejected: push runs only (the agent stalls while unrelated jobs are red); `workflow_dispatch` (anyone with write access can run it on any ref).
