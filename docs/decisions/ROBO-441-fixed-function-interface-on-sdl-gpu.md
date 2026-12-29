# ROBO-441: The game keeps its fixed-function calls; `engine/render` implements them on SDL_GPU

- Status: Accepted
- Date: 2026-12-29
- Affects: `engine/render`, `engine/dko`, packages, CI; amends [ROBO-018](ROBO-018-render-module-then-sdl-gpu.md) (the state functions keep OpenGL's names and the game still calls them), [0006](0006-sdl3-miniaudio-glad-platform-layer.md) (no glad), [0020](0020-package-and-release-format.md) (no `glad.txt`) and [0031](0031-linux-deb-package.md) (`libvulkan1` instead of `libgl1`), supersedes [ROBO-069](ROBO-069-windows-ci-draws-on-mesa-llvmpipe.md) and [ROBO-435](ROBO-435-driver-mipmaps-no-glu.md) (SDL_GPU makes the mipmaps)

## Context
- After ROBO-435 the client still made about 1,260 `gl*` calls in 42 files: state, matrices, fog, light, textures. They use about 60 functions.
- SDL_GPU has pipelines and shaders, and none of that state.

## Decision
- `engine/render/include/gl_state.h` declares those functions with OpenGL's names, values and meaning, and `gl_state.cpp` implements them. The callers don't change. glad, GLU and OpenGL are gone.
- One shader pair does what the game used of the fixed pipeline: per-vertex light, two textures, alpha test, linear fog.
- Vertices move to eye space on the CPU. Draws that differ only in the model view then join into one: a match with 14 bots went from about 3,900 draws a frame to 1,200.
- The frame is drawn into its own texture and copied to the window, so screenshots read that texture and a sample count (ROBO-442) has one place to go.
- Shaders are compiled by hand and committed (`shaders/compile.sh`): the build needs no shader compiler.
- The server links `dko_console`, the model loader without drawing.

## Consequences
- Windows needs Direct3D 12 at feature level 11_0 or Vulkan, Linux needs Vulkan 1.0, macOS Metal. Cards that only had OpenGL 2.1 no longer work.
- CI draws in software: Mesa's Vulkan driver on Linux, Windows' own Direct3D 12 (WARP) on Windows.
- The old goldens still pass.
- Rejected: new state names at every call site. It would touch 42 files and change nothing in the picture.
