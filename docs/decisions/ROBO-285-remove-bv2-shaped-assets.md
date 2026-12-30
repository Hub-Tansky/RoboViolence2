# ROBO-285: The base pack lists only assets the game can show

- Status: Accepted; amended by [ROBO-465](ROBO-465-modelled-ball-shells.md): the faces are removed too
- Date: 2026-12-24
- Affects: `content/base-pack.tsv`, `game/src/Skins.h`, `game/src/SkinTexture.cpp`, `game/src/Map.cpp` (`reloadTheme`), `game/src/GameVar.cpp`, `game/src/Game.cpp`; ROBO-285; amends [ROBO-258](ROBO-258-full-colour-skins-with-team-mask.md), [ROBO-259](ROBO-259-four-map-looks-alias-theme-ids.md) and [ROBO-279](ROBO-279-remove-bv2-data-paths.md)

## Context
- The base pack manifest was derived from the BV2 layout ([ADR 0065](0065-asset-pack-manifest.md)). 125 of its rows were never shown in a normal game: 122 without an art pack file (69 old theme textures, 23 BV2 skins, 11 medals, and menu, arrow, terrain and model textures), and `textures/BombMark`, `MiniMapAllied` and `MiniMapEnemy`, which nothing draws.
- Owner, 2026-12-24: the new art is in production; nothing has to stay compatible with the legacy theme art.

## Decision
- **Rows:** those 125 rows are removed, with the code that only loaded them.
- **Kept for now:** `textures/drip` and `sounds/rain2` (rain weather, whose code [ROBO-259](ROBO-259-four-map-looks-alias-theme-ids.md) keeps though no map picks it) and `sounds/impact` (menu bounce, never triggered). They go with that code in ROBO-393.
- **Themes:** a map's textures load from its look folder only. The 23 theme ids stay as aliases, so old maps still load.
- **Skins:** the Appearance page always lists the 17 faces. A name that is no face, on the wire or saved in `cl_skin`, is the default face, with or without the art pack.
- **No art pack:** the whole ball is one flat colour: the team colour, or the player's layer 1 colour outside team games. The skin cards then have no picture.
- **Layers 2 and 3:** `cl_greenDecal` and `cl_blueDecal` no longer change a ball. The cvars and packet fields stay, so the protocol is unchanged.

## Consequences
- Placeholder data is smaller, and a new base pack row must be an asset the game can show.
- Rejected: placeholder rows for the 17 faces (34 files only a client without the art pack would see).
