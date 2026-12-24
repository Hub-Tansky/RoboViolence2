# ROBO-349: Playtest a HIGH PR as a Mac build of its branch, not on staging

- Status: Accepted
- Date: 2026-12-24
- Affects: ADR 0060 (tiered merge), [AGENTS.md](../../AGENTS.md) "Agent rules", [docs/build/macos.md](../build/macos.md); ROBO-349

## Context
- ADR 0060 made HIGH PRs wait for "the owner's playtest on staging". Staging deploys only `main` (`tools/staging/README.md:5`, [ADR 0018](0018-staging-pull-deploy.md)), so a PR can't be tested there before it merges.
- CI builds no macOS package for a PR ([ADR ROBO-268](ROBO-268-macos-builds-on-main-and-nightly.md)), so there is no package to hand the owner either. On PR #264 the owner tested a branch build on the Mac.
- Many HIGH PRs touch only guard files (CI, hooks, review tools). They have nothing to play.

## Decision
A HIGH PR still waits for the owner's "merge". If it changes the game or its servers (visible or not, so also protocol and credentials), the agent first gives the owner the exact commands to build and run the branch on the Mac (`docs/build/macos.md`, "Test a pull request's build").

## Consequences
- A check that only staging can do (several players, public servers) becomes a `(post-deploy)` criterion and is ticked after the merge.
- Rejected: deploying PR branches to staging (staging is the check of `main`, and its trust anchor is main-only runs); macOS packages on PRs again (runner shortage, ADR ROBO-268).
