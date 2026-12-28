# ROBO-392: Sounds are OGG; drop the WAV loader

- Status: Accepted
- Date: 2026-12-28
- Affects: ROBO-392, `content/base-pack.tsv`, `tools/gen-placeholder-content.py`, `engine/zeven/src/dks.cpp`, `engine/zeven/CMakeLists.txt`, art pack 26; amends [0006](0006-sdl3-miniaudio-glad-platform-layer.md), [0065](0065-asset-pack-manifest.md) and [ROBO-278](ROBO-278-drop-bv2-asset-compatibility.md) decision 1

## Decision
- Effects and music are OGG Vorbis in the base pack and the art pack. Ids are unchanged. miniaudio is built with `MA_NO_WAV`.
- `stb_vorbis.c` is required to build the client. vcpkg's `stb` has it; a build without vcpkg downloads it ([Linux build](../build/linux.md#without-vcpkg-cloud-sessions)).
- Every placeholder sound is a copy of `tools/silence.ogg`: the generator is stdlib only and can't encode Vorbis.

## Consequences
- The art pack download shrinks from 63.2 MB to 54.9 MB.
- A third-party pack with WAV sounds is silent.
- Rejected: `stb_vorbis.c` vendored in this repository (every CI build already gets it from vcpkg).
