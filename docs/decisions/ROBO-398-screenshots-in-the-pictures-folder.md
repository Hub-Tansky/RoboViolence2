# ROBO-398: Save P and L screenshots as PNG in the OS's pictures folder

- Status: Accepted
- Date: 2026-12-25
- Affects: ROBO-398 (research: ROBO-286), `game/src/screengrab.cpp`, `game/src/Paths.cpp` `saveScreenshot`, `engine/zeven/src/dkw.cpp`; amends [ADR 0026](0026-screenshot-goldens.md) (`.png` instead of `.bmp`)

## Context
- P and L wrote `SS_<Unix time>.bmp` to `screenshots/` in the user folder, which Windows and macOS hide.
- SDL's `SDL_GetUserFolder` knows the pictures folder on every desktop OS and the screenshots folder on Windows only.
- The folder can exist and still refuse the write: Windows controlled folder access, a Flatpak sandbox.

## Decision
- P and L save `RoboViolence_<local date>_<time>.png` (L also `.txt`) to `<Pictures>/Screenshots/RoboViolence/`. When the OS names no folder or the write fails, they go to `<user folder>/screenshots/`.
- `BV2_PREF_DIR` and the `screenshot <name>` command keep everything in the user folder.
- Every screenshot is a PNG from `SDL_SavePNG`, and the console prints its full path.

## Consequences
- Old screenshots stay where they are.
- SDL writes RGBA with adaptive row filters, so `tests/screenshots.py` `read_png` undoes the filters and drops the alpha.
- Compressing a 1080p frame took about 540 ms (4K: 710 ms) on a cloud CPU, so a worker thread writes P and L screenshots and the match keeps running. A second press waits for the first file and takes the frame after that; further presses until then are ignored. The `screenshot` command writes at once, for scripts.
- Rejected: checking that the folder exists instead of trying the write (misses both refusals above); the Desktop on macOS (asks the user for consent); a folder setting in Options (the console shows the path).
