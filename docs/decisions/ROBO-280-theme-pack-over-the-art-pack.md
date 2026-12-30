# ROBO-280: A player's theme pack stacks over the art pack; a pack that breaks the manifest rules is refused

- Status: Accepted; amended by [ROBO-465](ROBO-465-modelled-ball-shells.md) (shells have no mask)
- Date: 2026-12-28
- Affects: `game/src/Paths.cpp` `pathsInit`, `game/src/ArtPack.cpp` `assetPackStack`, `game/src/main.cpp`; amends [0069](0069-asset-packs-stack-over-the-base-pack.md), [ROBO-260](ROBO-260-art-pack-downloads-beside-the-gpl-game.md), [ROBO-261](ROBO-261-build-option-fetches-game-assets.md), [ROBO-279](ROBO-279-remove-bv2-data-paths.md) decision 2

## Context
- `BV2_DATA_DIR`'s pack sat under the downloaded art pack, so it could not replace any art the art pack has.
- The owner wants themes, calendar events and tests of new art or music as packs that replace only some ids.

## Decision
- **Stack:** base pack < art pack < theme pack < a build's `url` pack. The theme pack is still the data root and the working directory.
- **Choice:** `--pack <name or folder>` on the client, else `BV2_DATA_DIR`. The value is first a name in `packs/` in the user folder, then a folder.
- **Check:** on the client, `pathsInit` applies the rules `tools/check-pack.py` applies without `--base` and stops at the first problem (it doesn't check that the file is valid UTF-8). The game then starts on the default art; the reason goes to stdout and the console. A rule changed in one place changes in the other.
- The dedicated server has no `--pack`; it still takes `BV2_DATA_DIR`, for maps, and only needs `main/pack.tsv` there, so a bad art row never costs a server its maps.

## Consequences
- An id the theme lacks comes from the art pack. A skin without its `_mask` gets the art pack's mask for that skin.
- `BV2_DATA_DIR` keeps its name until ROBO-282 renames such variables.
- Rejected: the `--base` rules (power-of-two sides, alpha), which need the images decoded before the window exists; running `check-pack.py` itself (players have no Python).
