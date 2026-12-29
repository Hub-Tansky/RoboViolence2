# ROBO-435: The driver makes the mipmaps, and nothing uses GLU

- Status: Superseded by [ROBO-441](ROBO-441-fixed-function-interface-on-sdl-gpu.md)
- Date: 2026-12-28
- Affects: ROBO-435, `engine/zeven/src/dkt.cpp`, `engine/dko/src/ePTexture.cpp`; amends [0006](0006-sdl3-miniaudio-glad-platform-layer.md)

## Context
- `gluBuild2DMipmaps` was the last GLU call. GLU was also the only library that made the server need OpenGL packages.

## Decision
- Textures upload with `GL_GENERATE_MIPMAP`, part of OpenGL since 1.4.
- The build no longer looks for OpenGL or GLU. SDL loads the system's OpenGL at run time, in the client only.

## Consequences
- The smaller texture levels can differ slightly between drivers. The screenshot goldens pass unchanged on Mesa.
- A texture whose size isn't a power of two keeps its size instead of being rescaled. OpenGL 2.1 allows that.
- Rejected: keeping `gluBuild2DMipmaps`. The server would still need the OpenGL packages, and SDL_GPU (ROBO-441) has no use for GLU.
