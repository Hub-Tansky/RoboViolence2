# ROBO-061: CI repeats a build once when only link steps on locked files failed

- Status: Accepted (ROBO-430 adds the message `Access is denied.`; the same cause is assumed, not confirmed)
- Date: 2026-12-25
- Affects: `tools/ci-build.py`, `.github/workflows/build.yml`; ROBO-061

## Context
- `build (win-x64-msvc)` now and then fails linking one test executable with "The process cannot access the file because it is being used by another process" (e.g. [`test_lang.exe`](https://github.com/Hub-Tansky/RoboViolence2/actions/jobs/159884164501)). A re-run passes. The log doesn't name the other process.
- `ninja -k 0` finishes every other step first, so repeating the command only redoes the failed links.

## Decision
`build.yml` builds through `tools/ci-build.py`, which repeats the build command once when every failed Ninja step is a "Linking" step whose output has that message. Any other failed step, or a second failure, fails the build.

## Consequences
- A locked file costs seconds instead of a re-run of the job, and shows as a warning on the run page.
- The Release configure, build and test are separate steps: as one PowerShell script, a failed Release build went on to the tests.
- The check depends on the English message and Ninja's output format; if either changes, the build fails as before, without a retry.
- Rejected: retrying every failed build (hides real errors, doubles their time); re-running the job from `ci-retry.yml` (a full rebuild); excluding the build folder from Defender (nothing shows Defender holds the file).
