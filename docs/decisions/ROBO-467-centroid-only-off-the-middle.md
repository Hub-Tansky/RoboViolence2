# ROBO-467: At surface edges, take the mipmap from the pixel's middle; floor plates skip centroid

- Status: Accepted
- Date: 2026-12-30
- Affects: `engine/render/shaders/fixed.hlsl`, floor plates; narrows the centroid rule in [ROBO-442](ROBO-442-msaa-with-interface-on-pixel-edges.md)

## Context
- With MSAA the lines between floor plates blinked while the camera moved. Centroid coordinates jump from pixel to pixel at a surface's edge, so the mipmap picked from them was wrong, and the line was read beside its middle.

## Decision
- The world shader uses centroid coordinates only where they differ from the pixel's middle, and picks the mipmap from the middle.
- `GL_TEXTURE_SEAMLESS` (our own texture parameter) turns centroid off for a texture that goes on past the surface's edge. Floor plates set it. Atlases must not.

## Consequences
- The floor looks the same at every `r_msaa`.
- Pixels at surface edges read the texture twice.
- Rejected: explicit gradients in every pixel. Mesa's software driver then drops anisotropic filtering, and they can be slower.
