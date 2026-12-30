# render

Takes geometry and state from the client and draws them with SDL_GPU: Metal, Direct3D 12 or Vulkan ([ADR ROBO-441](../../docs/decisions/ROBO-441-fixed-function-interface-on-sdl-gpu.md)).

| File | What |
|---|---|
| `include/draw.h` | `robo::draw` (alias `draw`): `begin`, `color`, `normal`, `texCoord`, `vertex`, `end`; `sphere`, `sphereWire` |
| `include/gl_state.h` | The `gl*` functions and constants the game uses, OpenGL 2.1 in name and meaning, except `GL_TEXTURE_SEAMLESS` ([ADR ROBO-467](../../docs/decisions/ROBO-467-centroid-only-off-the-middle.md)). Not OpenGL: they fill the frame below |
| `include/render.h` | `robo::render`: start, stop, vsync, present, read the frame back |
| `src/gl_state.cpp` | State, matrix and attribute stacks; moves vertices to eye space and joins neighbouring draws |
| `src/gpu.*` | The recorded frame, pipelines, samplers, textures. The frame is drawn into its own texture, then copied to the window. MSAA level: `start()`, from `r_msaa` |
| `shaders/` | `fixed.hlsl` (light, texture, alpha test, fog) and `compile.sh`, which makes `shaders.inc` for all three APIs |

- **Depends on:** SDL3. No other engine module, and no graphics header in `include/`.
- **Used by:** `bv2`, `zeven_client`, `dko`.
- **Gotchas:** upright rectangles in a flat projection move to pixel edges ([ADR ROBO-442](../../docs/decisions/ROBO-442-msaa-with-interface-on-pixel-edges.md)). A direct `glColor*` inside a `draw::begin`/`end` block applies to the whole block. Wide lines are quads; one with an end behind the camera is left out, and polygons drawn as lines are one pixel wide. A hidden window still needs `present(false)`, or deleted textures pile up.
