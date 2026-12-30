# ROBO-442: Smooth the world with MSAA, and put interface rectangles on pixel edges

- Status: Accepted; amended by [ROBO-467](ROBO-467-centroid-only-off-the-middle.md)
- Date: 2026-12-29
- Affects: `engine/render`, `r_msaa`, textures drawn in the world and the interface

## Context
- Walls seen from the side were blurry, edges jagged, and icons shrank without mipmaps (asset audit in ROBO-442).
- The world and the interface are drawn into one texture. With MSAA, a one pixel menu line that doesn't start on a pixel edge spreads over two paler pixels.

## Decision
- The frame has 4 samples a pixel by default. `r_msaa` (0, 2, 4, 8) is read when the window opens and isn't in Options. A device that can't do the level gets the next lower one, and the log says which.
- `engine/render` moves the edges of upright rectangles in a flat projection to pixel edges, and their texture coordinates with them (`snapToPixels` in `src/pixel_snap.h`). They cover the same pixels as without MSAA.
- In the world the shader reads texture coordinates inside the surface (`centroid`). At a pixel's middle they can point at the next picture of an atlas, which showed as a line at pipe joints (ROBO-399). The interface doesn't use it: it blurs text along each rectangle's diagonal.
- A texture with blended mipmaps (`DKT_FILTER_TRILINEAR`) also gets 8x anisotropic filtering. World textures, skins and icons use it.

## Consequences
- Menus and text look the same at every `r_msaa`. Turned rectangles are smoothed, and so are `GL_LINES`: the `r_showLatency` graph gets paler bars.
- MSAA 4x takes about 66 MB more graphics memory at 1080p and 265 MB at 4K (calculated).
- Rejected: resolving before the interface and drawing it without MSAA. The menus draw 3D between their parts, so the frame would have to switch back.
- Rejected: smoothing in a shader afterwards (FXAA). It blurs text and texture detail.
