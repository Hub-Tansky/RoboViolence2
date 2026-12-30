# dko

Loader and renderer for the `.DKO` model format (chunked binary, exported from 3ds Max) with ray and sphere intersection against an octree.

- **API:** `include/dko.h`, prefix `dko*` (`dkoLoadFile`, `dkoRender`, `dkoGetDummyPosition`, `dkoTintMaterial`, ray/sphere tests).
- **Format:** `src/dko-chunk-info.txt`; `src/CHUNKINF.H` is Autodesk's 3DS chunk list (3DS import). New `.DKO` files, static or vertex-animated, come from glTF through `tools/gltf-to-dko.py` (ADR 0070, ADR ROBO-247).
- **Depends on:** `zeven_core` (types, `dkt` textures); `dko` also needs `render`. `dko_console` is the same without drawing, for the server and tools.
- **Used by:** `bv2`, `bv2dedicated` (the server loads models for collision and dummies).

## Gotchas

- Models are indexed in a fixed array of 1024; `dkoLoadFile` returns an ID, 0 on failure (`dkoGetLastError`).
- An empty-but-valid model (version, time info, end chunk) loads, so placeholder assets work (`tools/gen-placeholder-content.py`).
- The original `.DKO` files are removed; the build generates placeholders (`tools/gen-placeholder-content.py`).
