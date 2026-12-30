# ROBO-469: Wall shadows stay baked: 16 sun rays a texel, 16 texels a cell

- Status: Accepted
- Date: 2026-12-30
- Affects: `game/src/MapLight.h`, `floorAO` in `game/src/MapDecor.h`, `Map::buildLight`; amends [ROBO-295](ROBO-295-baked-light-map-over-map-pieces.md) (4 texels a cell)

## Context
- Shadow edges ran diagonally in soft steps with blobs at corners: 4 texels a cell, and a walk toward the sun in 0.18 cell steps that could miss a wall's corner.
- SDL_GPU allows a shadow shader (ADR ROBO-441). Measured on an M3 at 1080p: 2.9 ms a frame with 16 rays, 1.1 ms with 6, against 0.2 ms for a light map.

## Decision
- **Bake, no shader.** The sun and the walls don't move, and 16 texels a cell already look like the per-pixel picture. Maps over 128 cells a side get 8, for memory and loading time.
- **16 rays a texel over a sun disc**, walked cell by cell so no corner is missed. The shadow is sharp at its wall and softer away from it, and reaches as far as the wall's height says, up to about a quarter of a cell longer than before.
- Light pools use the same walk with 8 rays from a small disc, or their edges behind corners would show steps at 16 texels.
- **An edit bakes only its surroundings** (`relitCells`), so painting walls in the editor stays quick. `test_map_light` compares it with a full bake.
- The contact shadow (`floorAO`) goes around outer corners.

## Consequences
- Loading bakes 0.03 to 0.12 s of light on an M3 (GrimSiege, DM-CyberLab), and the client keeps the light map in memory (4 MB for a 48 x 48 map) for edits.
- Rejected: real-time shadow maps. Only moving things need them, and no item asks for that.
