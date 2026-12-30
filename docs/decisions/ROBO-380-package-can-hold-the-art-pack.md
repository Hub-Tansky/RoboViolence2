# ROBO-380: Let a package hold the art pack through an install option

- Status: Accepted (amended by [ROBO-474](ROBO-474-client-binary-is-roboviolence.md): `share/roboviolence`)
- Date: 2026-12-24
- Affects: `CMakeLists.txt`, `cmake/RV2Assets.cmake`, `NOTICE.txt`; ROBO-380, ROBO-052 (Flathub); amends ADRs [ROBO-260](ROBO-260-art-pack-downloads-beside-the-gpl-game.md), [ROBO-261](ROBO-261-build-option-fetches-game-assets.md) and [ROBO-266](ROBO-266-packages-ship-the-art-licence-texts.md)

## Context
- A Flatpak is built offline from listed sources. Downloading 63 MB on first start would need `curl` and `tar` in the sandbox and repeat for every user of the computer.
- The art licence allows an unmodified, complete pack in a package built from an official release (section 2b).
- The game already stacks `packs/robo_art` beside its `main/` when `VERSION` matches the pin, and then downloads nothing (`bv2::assetPackStack`).

## Decision
- `-DRV2_INSTALL_ART_PACK=<archive>` installs the whole pinned pack to `share/bv2/packs/robo_art`, and the game's licence texts to `share/licenses/roboviolence2`. A missing file, another hash or an incomplete pack stops CMake.
- It is off by default. The `.deb`, `.tar.gz`, Windows and macOS packages still download the art.
- One `NOTICE.txt` covers both kinds of package.

## Consequences
- A package that uses the option must update its art archive together with the game version; the hash check catches a mismatch.
- Rejected: a download at configure time (packagers build offline); a warning and placeholders on failure, as `RV2_ASSETS` does (a store package would ship without its art); installing `runtime/packs` (it can hold an unchecked `url` pack).
