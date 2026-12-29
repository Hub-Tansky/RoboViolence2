# ROBO-279: The game reads no BV2 data; a data root must be a pack with main/pack.tsv

- Status: Accepted; amended by [ROBO-285](ROBO-285-remove-bv2-shaped-assets.md): decision 4 no longer waits for the art pack; stack order amended by [ROBO-280](ROBO-280-theme-pack-over-the-art-pack.md)
- Date: 2026-12-09
- Affects: `game/src/Paths.cpp`, `game/src/AssetRegistry.cpp`, `game/src/main.cpp`, `game/src/Skins.h`, `cmake/RV2Assets.cmake`, `packaging/make_deb.py`; supersedes [0033](0033-first-run-dialog-recommends-bv2-zip.md), [0040](0040-first-run-downloads-original-data.md), [0042](0042-game-assets-option-remembers-placeholders.md); amends [0016](0016-player-data-lookup-and-package-content.md), [0069](0069-asset-packs-stack-over-the-base-pack.md), [ROBO-261](ROBO-261-build-option-fetches-game-assets.md); carries out [ROBO-278](ROBO-278-drop-bv2-asset-compatibility.md) decision 1

## Context
- ADR ROBO-278 made the original BaboViolent 2 data unsupported. On main a fresh install still showed the "Download and play" box before the art pack download (`bv2::chooseDataDir`), also when the Windows installer launched the game: a release blocker (audit 2026-12-09).
- The code that only served the BV2 data: the first-run box and progress window (`DataDirPicker`), the upstream zip download (`DataDownload`, `BV2_UPSTREAM_COMMIT`), the folder search (Downloads, Desktop, Documents, Program Files), `original/` beside the pref dir, the `data-dir.txt` choice (ADR 0042), `RV2_ASSETS=original` and the stack rule "a pack without `main/pack.tsv` hides the base placeholders" (ADR 0069).
- Players of v0.0.6 and older can have a BV2 skin name (`skin05`) saved in `cl_skin`, and older peers send such names.

## Decision
1. **Removed:** the first-run box, the BV2 download, the folder search, the `original/` folder use, `RV2_ASSETS=original` (it warns and is skipped; an old `runtime/packs/original` is deleted at configure) and the BV2 stack rule with their tests. `sha256File` and `replaceDir` move to `ArtPack.cpp`. The `.deb` no longer depends on `unzip`.
2. **Data root:** `BV2_DATA_DIR` (the folder, or its parent when it names `main/`) is used only when it holds `main/pack.tsv`; anything else is refused with one log line and the game runs on the package's data. A pack without `pack.tsv` contributes no files.
3. **Old choices:** an existing `data-dir.txt` is ignored with one log line and left in place; the player's `original/` folder is never deleted.
4. **Old skins:** with the art pack's faces installed, a skin name that is not a face draws the default face (`skins::drawnName`), and a saved `cl_skin` that is not a face is replaced by `skin10` once at start.
5. **Kept:** the original-asset hash list, `tools/check-original-assets.py`, the install check (`rv2_original_hashes`) and the package check; every loader the base pack, the art pack or `content/maps/` uses (ROBO-285 cleans old formats later).

## Consequences
- A fresh install shows no box before the menu and downloads only the art pack.
- Someone with BV2 data in `BV2_DATA_DIR` gets the default art and a log line, not the BV2 look. Players choose other art through theme packs (ROBO-280).
- Rejected: deleting `data-dir.txt` or `original/` (the old build still uses them; the old folder stays untouched, ADR ROBO-281); accepting a folder with `main/textures` but no manifest (that is exactly the BV2 data).
