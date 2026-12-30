# ROBO-069: Windows CI draws on a pinned Mesa llvmpipe build

- Status: Superseded by [ROBO-441](ROBO-441-fixed-function-interface-on-sdl-gpu.md) (the client draws with Direct3D 12, so CI uses WARP); amended by [ROBO-474](ROBO-474-client-binary-is-roboviolence.md)
- Date: 2026-12-26
- Affects: `.github/workflows/build.yml` (`package-smoke`: `MESA`, `MESA_SHA256`); ROBO-069

## Context
- GitHub's Windows runners have no OpenGL driver, and the client needs OpenGL 2.1, so `package-smoke` can't start it without a software renderer.
- The step downloads `mesa3d-26.0.3-release-msvc.7z` from [mesa-dist-win](https://github.com/pal1000/mesa-dist-win) and copies its DLLs beside `bv2.exe` in the extracted package. They run only in that job; no package we publish holds them.
- `MESA_SHA256` came from our own first download (2026-10-17). `osv-vcpkg` doesn't cover the file.
- The publisher gives no checksum or signature file. GitHub [records a SHA-256 of every release asset](https://github.blog/changelog/2025-06-03-releases-now-expose-digests-for-release-assets/) when it is uploaded; for this file it equals our pin (compared 2026-12-26).

## Decision
Keep Mesa llvmpipe from mesa-dist-win, pinned by version and SHA-256. Whoever handles the monthly `vcpkg-baseline` PR also bumps Mesa, in its own PR, when the pin is over six months old; sooner if the Mesa step breaks. The new hash must equal the asset's `digest`:

```sh
gh api repos/pal1000/mesa-dist-win/releases/tags/<version> --jq '.assets[] | select(.name | endswith("-release-msvc.7z")) | .digest'
```

## Consequences
- The digest proves the file didn't change since its upload, not that the publisher's build is clean.
- Nothing reminds anyone of the six months: a stale pin costs an old renderer in CI, not players.
- Rejected: no client start on Windows (a broken Windows package would reach players first); WARP (Direct3D only, the client draws with OpenGL); building Mesa in CI (long build and its own toolchain to maintain).
