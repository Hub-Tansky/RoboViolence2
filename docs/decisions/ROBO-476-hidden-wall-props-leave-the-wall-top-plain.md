# ROBO-476: Hidden wall-top props are dropped after placement, not re-picked

- Status: Accepted
- Date: 2026-12-30
- Affects: `game/src/MapProps.h`, `game/src/MapOverrides.h`, `game/src/EditorTools.cpp`; amends [ROBO-296](ROBO-296-wall-top-props-from-the-map-seeds.md); rv2-docs ROBO-476

## Context
- The owner wants four loose props gone from every map, with the theme's plain wall top in their place, and the art kept: Winter Coming cells 9, 11 and 14, Scrap Deck cell 5.
- A cell number is another prop in each look, so a hidden cell belongs to a look.
- Props come from the map seeds or from a map maker's pick saved in the map (ROBO-298), players' maps included.

## Decision
Each look lists its hidden cells in `LOOK_PROPS` (`hiddenCells`). `placeProps` places as before and drops them last, whether the seeds or a map maker picked them. The editor's prop cycle skips them.

## Consequences
- Every other prop stays where it was; Winter Coming and Scrap Deck carry fewer props.
- Scrap Deck's exhaust smoke (ROBO-311) has no pipe left to rise from, so it does not show. Its code and art stay: clearing the bit brings both back.
- Client only: no map file, art pack, protocol or server change.
- Rejected: picking among the shown cells only (moves other props' kinds on every map and fills the spots); clearing the cells in the art pack (deletes the art, and smoke would rise from an empty wall top); editing the maps (misses seeded props and players' maps).
