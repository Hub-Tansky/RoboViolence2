# ROBO-475: The server binaries are `roboviolence-server` and `roboviolence-master`; hosts keep their paths

- Status: Accepted
- Date: 2026-12-30
- Affects: `game/CMakeLists.txt`, `masterserver/CMakeLists.txt`, `packaging/` (with `docker/`), `tools/playtest/agent.sh`; ROBO-475, ROBO-283; amends [0020](0020-package-and-release-format.md), [0031](0031-linux-deb-package.md), [0051](0051-release-symbols-kept-privately-per-tag.md) and [ROBO-278](ROBO-278-drop-bv2-asset-compatibility.md) decision 4 (the server binaries are renamed before ROBO-283 and not in a commit of their own); follows [ROBO-474](ROBO-474-client-binary-is-roboviolence.md)

## Context
- The install folder and the Linux packages still showed `bv2dedicated` and `bv2master`. The owner chose the new names on 2026-12-30.
- Staging deploys every `main` commit by itself; production is deployed by hand. Both keep their data in volumes mounted at `/var/lib/bv2`.

## Decision
- `OUTPUT_NAME` renames the two programs. The CMake targets keep their names, as in ROBO-474.
- In the images only the two files under `/opt/bv2/` and the entrypoints change. Image, service, volume and compose project names, `/var/lib/bv2`, `BV2_*` variables and the ports stay, so a deploy or a rollback needs no step on the host.
- An installer update deletes `bv2dedicated.exe` and `bv2master.exe`.
- The playtest agent takes packages with either name.

## Consequences
- A server host's own script or service that starts `bv2dedicated` or `bv2master` must use the new name: the release notes say so. `run-server` and `run-master` scripts keep working.
- The playtest agent on the Mac is a hand copy: copy `tools/playtest/agent.sh` again before the first `main` build with the new names, or it refuses the package.
- Symbols of releases up to v0.0.9 are under the old names.
- Rejected: moving `/var/lib/bv2` now (needs a data copy on every host; stays in ROBO-283); links under the old names (keep the old name visible).
