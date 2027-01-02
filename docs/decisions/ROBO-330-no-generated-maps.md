# ROBO-330: The game ships and tests only its own maps

- Status: Accepted
- Date: 2026-12-11
- Affects: `tools/gen-placeholder-content.py`, `CMakeLists.txt`, `game/src/CHost.cpp`, `game/src/Paths.cpp`, `tests/CMakeLists.txt`, `tests/e2e/e2e.py`, `tests/golden/`, `tests/autotest/`, `tools/playtest/agent.sh`; ROBO-330 (owner 2026-12-10); amends [ADR 0054](0054-game-ships-its-own-maps.md) and [ADR ROBO-264](ROBO-264-art-pack-checks-and-fixture.md)

## Context
- `tools/gen-placeholder-content.py` wrote four 16x16 maps (DM-, TDM-, CTF-, SND-Placeholder) into `runtime/main/maps`, and packaging copies that folder, so the v0.0.7 app listed them in the map editor. ROBO-313 hid them only in the Host tab.
- Owner: "we do not need placeholder maps at all now. CI and e2e can use default maps."

## Decision
- The generator writes no maps, and deletes the four old files from a build tree it wrote them to. `main/maps` holds only `content/maps` (`tests/test_content_maps.py` checks the build's copy).
- Tests that need one layout pin a game map: e2e, autotests and goldens use Rig (small, open west end); `test_bots` uses DirtyTroll; `bot_sim` plays every map of the CTF, TDM and FFA rotations (ROBO-332, ROBO-511); the playtest agent defaults to DirtyTroll.
- The Host tab filter `bv2::hostMapNames` goes with the maps.
- ADR 0054's "beside the placeholders" and "set the placeholder map themselves", and ROBO-264's "`art-pack-game` shows CTF-Placeholder", now read as above.

## Consequences
- Goldens that show a map change when its layout or look changes; regenerate them in the same PR (`docs/build/linux.md`).
- Rejected: keeping test maps in a test-only folder (owner chose none).
