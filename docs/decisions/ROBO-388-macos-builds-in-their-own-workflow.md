# ROBO-388: macOS builds run in their own workflow, in one job, retried about hourly

- Status: Accepted
- Date: 2026-12-24
- Affects: `.github/workflows/macos.yml`, `build.yml`, `ci-retry.yml`, `.github/actions/package-smoke`, `packaging/store-symbols.sh`, `tools/playtest/agent.sh`; ROBO-388 (owner 2026-12-24); amends [ADR 0041](0041-macos-ci-runner-not-acquired-retry.md), [ADR 0056](0056-main-ci-runs-finish-notify-nightly-fuzz.md), [ADR ROBO-268](ROBO-268-macos-builds-on-main-and-nightly.md) and [ADR ROBO-354](ROBO-354-playtest-agent-takes-nightly-builds.md)

## Context
- From 2026-12-17 to 2026-12-24, 26 of 35 finished `build` runs on `main` failed. In all 26 the last attempt's only bad job was a macOS job that got no runner (ADR 0041).
- In 13 of the 26 the macOS build had passed and only `package-smoke (macos-arm64)`, a 20 s job, got no second runner.
- `ci-retry` made its three attempts back to back. On weekdays between 12:00 and 21:00 UTC about 1 in 5 macOS jobs got a runner; on two weekends all 11 did.
- Its `--failed` re-run also re-ran real failures in the same run, so stuck bots on Linux ASan (runs 51002361635 and 51276117817) went unnoticed.

## Decision
- `macos.yml` builds, tests, packages and start-checks macOS in one job, on pushes to `main` and `release/**` and nightly. `build.yml` has no macOS job, except that a `v*` tag calls `macos.yml`, since the release needs its files in the same run.
- The start check runs on the build's runner with the build tree moved away, so a library still linked from `build/` fails.
- `ci-retry` re-runs a runner-less `macos` run after 45 min, up to 8 attempts, while its commit is the branch head and has no green macOS run. `build` runs, a tag's included, are still re-run at once, up to 3 attempts.
- The playtest agent takes successful `macos` runs.

## Consequences
- A red `build` on `main` is a real failure. A red `macos` run with a cancelled job is a missing runner; a real macOS failure pings ntfy.
- A merge followed by another within the hour may get no macOS result of its own; the newer commit's run covers it.
- A waiting retry holds one Linux runner for 45 min (free on a public repository).
- The installed copy of `agent.sh` on the owner's Mac must be replaced, or it finds no macOS package.
- Rejected: only merging the two macOS jobs (a missing runner still turns `main` red); macOS on nightly and tags only (breakage shows up a day later); an hourly `schedule` instead of the wait (the nightly here starts about 6 h late); a self-hosted runner (ADR ROBO-268).
