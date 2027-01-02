# ROBO-512: CI tests each build against the last release

- Status: Accepted
- Date: 2027-01-01
- Affects: `.github/workflows/build.yml` (`release-compat`, `windows-update`), `tests/e2e/e2e.py` (`old_client`, `old_server`); ROBO-512

## Context
- Players and hosts don't update on the same day. `GAME_VERSION_SV`/`CL` is the same in v0.0.9 and now, so both sides accept each other, while messages were added since. Nothing ran the two together.
- The installer check in `build` imitates an old install with empty files, so it can't see what the old installer left.

## Decision
- `release-compat` runs the published Linux packages: the old client on the new server and the new client on the old server. Each joins, downloads the map, spawns, is shot by a bot, and neither side may refuse a message of the other (a v0.0.9 server ignores `NET_CLSV_CAPABILITIES`).
- `windows-update` installs the published Windows installer, updates it with the new one and starts the result.
- The release's tag and SHA-256 are pinned in `build.yml`. After a release, move both jobs to it. From the first release after v0.0.9 on, the programs in `old_client` and `old_server` are `roboviolence` and `roboviolence-server`.
- A change that breaks the old release on purpose bumps `GAME_VERSION_SV`/`CL`; with the owner's approval, that PR also switches `release-compat` off until a release speaks the new version (an exception to REVIEW.md section 4).

## Consequences
- Both jobs run on every build that makes packages, and a failure on `main` or `release/**` pings the owner. They are not required checks.
- Rejected: building the old tag in CI (slow, and not the files players have); the latest release by API (a new release would change what a green check means without a commit).
