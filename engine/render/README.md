# render

Takes geometry from the client and hands it to the graphics system: OpenGL 2.1 today, SDL_GPU next ([ADR ROBO-018](../../docs/decisions/ROBO-018-render-module-then-sdl-gpu.md)).

- **API:** `include/draw.h`, namespace `robo::draw` (alias `draw`): `begin`, `color`, `normal`, `texCoord`, `vertex`, `end`; `sphere`, `sphereWire`. Every begin/end block is one batch.
- **Depends on:** glad (its target is defined in `engine/zeven/CMakeLists.txt`). No other engine module, and no graphics header in `include/`.
- **Used by:** `bv2`, `zeven_client` (text).
