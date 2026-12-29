# ROBO-018: Draw through an independent `engine/render` module, then move it to SDL_GPU

- Status: Accepted (backend: [ROBO-441](ROBO-441-fixed-function-interface-on-sdl-gpu.md))
- Date: 2026-12-28
- Affects: ROBO-018, ROBO-433 to ROBO-435, ROBO-441, `engine/render`; confirms [0003](0003-keep-opengl-2.1-then-sdl-gpu.md) after the re-check that [0062](0062-asset-packs-mode-modules-client-independent-server.md) asked for

## Context
- 0062 asked for a new look at SDL_GPU when this work starts, because a web client (ROBO-267) needs a web backend.
- SDL has no web backend for SDL_GPU in a release. A WebGPU one is an [open pull request](https://github.com/libsdl-org/SDL/pull/16020) with no merge date.
- Apple has set no date for removing OpenGL; SDL_GPU draws through Metal and doesn't depend on it.

## Decision
- The target after OpenGL 2.1 is **SDL_GPU** (owner, 2026-12-28).
- Drawing moves into `engine/render`, a module of its own that depends on no other engine module. Its public headers name no graphics API, so the change of backend stays inside it.
- It draws with OpenGL 2.1 until every caller has moved (ROBO-433, 434, 435). The SDL_GPU backend is ROBO-441.
- Path to the web: the same module on SDL_GPU's WebGPU backend, once SDL ships it.

## Consequences
- No browser client until then. If SDL drops the backend, the web needs a second backend inside `engine/render`.
- Fixed-function state (matrices, blending, fog, lighting, texture settings) is still set with `gl*` calls in the game. ROBO-441 has to move it into the module, with shaders.
- Rejected: OpenGL ES 3 / WebGL 2. It runs in browsers today, but on the Mac it needs Apple's deprecated OpenGL or Google's ANGLE library.
