# ROBO-337: The editor has no bomb sites; the decoration tool picks the wall under the mouse

- Status: Accepted
- Date: 2026-12-24
- Affects: `game/src/Editor.cpp`, `game/src/EditorTools.*`, `game/src/EditorPick.h`, `game/src/Map.*`, `game/src/ViewGeometry.h`; ROBO-337

## Context
- The editor placed two bomb sites that no game mode reads: `GAME_TYPE_SND` (3, "Champion") has only spawn and score rules, and the Host tab doesn't offer it.
- Every tool looked at the floor under the mouse and stopped one tile inside the map. The decoration tool could not reach the border walls, and on a tall wall it changed another tile than the one under the mouse.
- At the default zoom the tool panel hid the map's right columns.

## Decision
- The bomb site tools, their T and Y keys, the marks on the map and `Map::objective` are gone. The map format stays at 20203: `Map` skips the two vectors and the editor writes zeros, so older builds still read new maps. Saving an old map drops its bomb sites.
- `pickDecorCell` follows the mouse ray down to the first wall it meets, border walls and corners included. Only the decoration tool uses it: wall heights on the border stay fixed, because the border keeps players inside the map.
- The editor's camera pans to the map's right edge (`view::clampEditorCameraX`). The match camera keeps its margins.
