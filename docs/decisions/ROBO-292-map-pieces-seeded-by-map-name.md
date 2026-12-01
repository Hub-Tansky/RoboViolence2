# ROBO-292: Map pieces are seeded by the map name, not the cell data

- Status: Accepted
- Date: 2026-12-01
- Affects: `game/src/MapDecor.h`, `game/src/MapRender.cpp`; refines [ROBO-289](ROBO-289-automatic-map-decoration-and-faked-lighting.md) decision 1; rv2-docs ROBO-292, ROBO-293

## Context
- ADR ROBO-289 picks every piece "from a hash of the map content plus the cell position", and ROBO-293 asks that editing one cell only changes the pieces next to it.
- A hash of the whole cell data changes with every edit, so every plate, decal and wall piece on the map would reshuffle in the editor.
- The approved mock maps (rv2-docs map-art-round-a `tools/export_map_a.py`) used a hash of the cell data; they were a one-off picture, not a contract for the seed.

## Decision
- The seed is FNV-1a of the map name with letters folded to lower case (`mapSeed`); every pick is a hash of seed, cell position and a salt per kind of pick, and reads only the cell and its 8 neighbours. Pillars sit on a lattice of every 4th cell along a straight run, offset by the seed, so a run keeps its pillars when it grows.
- Every client loads a map by its name, so all clients see the same pieces.

## Consequences
- Saving a map under another name reshuffles its pieces.
- `tests/test_map_decor.cpp` checks that editing one cell changes only the picks in the 3 x 3 cells around it.
