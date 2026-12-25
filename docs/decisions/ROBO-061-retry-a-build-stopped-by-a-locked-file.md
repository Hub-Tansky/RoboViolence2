# ROBO-061: CI repeats a build once when only link steps on locked files failed

- Status: Accepted
- Date: 2026-12-25
- Affects: `tools/ci-build.py`, `.github/workflows/build.yml`; ROBO-061

## Context
- `build (win-x64-msvc)` now and then fails linking one test executable with "The process cannot access the file because it is being used by another process" (e.g. [`test_lang.exe`](https://github.com/Hub-Tansky/RoboViolence2/actions/jobs/159884164501)). A re-run passes. The log doesn't name the other process.
- `ninja -k 0` finishes every other step first, so repeating the command only redoes the failed links.

## Decision
`build.yml` builds through `tools/ci-build.py`. It repeats the build command once, after 5 s, when every failed Ninja step is a "Linking" step whose output has that message, and prints a warning annotation. Any other failed step, or a second failure, fails the build. The Release configure, build and test are separate steps, so a failed Release build stops the job there.

## Consequences
- A locked file costs seconds instead of a re-run of the job.
- The check depends on the English message and Ninja's output format; if either changes, the build fails as before, without a retry.
- Rejected: retrying every failed build (hides real errors, doubles their time); re-running the job from `ci-retry.yml` (a full rebuild); excluding the build folder from Defender (nothing shows Defender holds the file).
