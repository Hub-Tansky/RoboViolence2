# ROBO-467: At surface edges, take the mipmap from the pixel's middle; floor plates skip centroid

- Status: Accepted
- Date: 2026-12-30
- Affects: `engine/render/shaders/fixed.hlsl`, floor plates; narrows the centroid rule in [ROBO-442](ROBO-442-msaa-with-interface-on-pixel-edges.md)

## Context
- With MSAA the lines between floor plates blinked while the camera moved.
- Centroid coordinates jump from pixel to pixel at a surface's edge. The mipmap picked from them was wrong, and the line was read beside its middle (`engine/render/shaders/fixed.hlsl:105`).
- Each plate ends in half of the dark line, so its neighbour goes on where it ends (`game/src/MapRender.cpp:383`).

## Decision
In the world the mipmap always comes from the pixel's middle, also where the coordinates are centroid ones. Floor plates turn centroid off with `GL_TEXTURE_SEAMLESS`, a texture parameter of our own; an atlas must not.

## Consequences
- The floor looks the same at every `r_msaa`.
- Pixels at surface edges read the texture twice.
- Rejected: explicit gradients in every pixel. Mesa's software driver then drops anisotropic filtering, and they can be slower.
