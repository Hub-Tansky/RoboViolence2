# ROBO-315: CI checks the pinned art pack, without goldens

- Status: Accepted
- Date: 2026-12-10
- Affects: `.github/workflows/art-pack.yml`, `tests/real_art_pack.py`, `tests/art_pack_fixture.py`, `tests/run_autotest.py`, `tests/screenshots.py`, `tests/e2e/e2e.py`; ROBO-315 (refactor A6, owner choice 2026-12-10)

## Context
- The client downloads the art pack `game/src/ArtPack.cpp` pins (URL, SHA-256, byte count, ROBO-260). CI builds use `RV2_ASSETS=none` ([ADR ROBO-261](ROBO-261-build-option-fetches-game-assets.md)) and the art-pack tests run on a flat-colour fixture ([ADR ROBO-264](ROBO-264-art-pack-checks-and-fixture.md)); rv2-art has no CI. A bad pin (wrong hash or size, a pack that fails `check-pack.py --base`, a texture the client can't load) was found only in a playtest.
- Pixel goldens on the real art change with every pack: each pin would need a golden regeneration, and the real pack never enters this repository.

## Decision
- `tests/real_art_pack.py` downloads the pinned pack, checks byte count and SHA-256 against the pin, unpacks it with `tools/safe-extract.py` and runs `tools/check-pack.py --base`.
- `RV2_TEST_ART_PACK=<unpacked pack>` makes the art-pack client tests use that pack instead of the fixture (`art_pack_fixture.pack_dir`): `autotest_art_pack_looks`, `e2e_ctf_capture_art_pack` and the `screenshot_art-pack-*` scripts. On the real pack they also fail when the client prints an asset load failure (`art_pack_fixture.MISSING`); the screenshots are kept as `<name>-real.png` and never compared with a golden.
- `art-pack.yml` (not required) runs both on a PR that changes the pin or these scripts, nightly on `main` (a failure pings ntfy) and by hand, and uploads the screenshots as an artifact.

## Consequences
- A broken pin fails a PR check before merge; a pack removed from GitHub Releases fails the nightly.
- The fixture tests and goldens are unchanged and stay the required check.
- Rejected: goldens on the real pack (regenerated on every pin); fetching the pack in the required `smoke` job (50 MB download on every PR).
