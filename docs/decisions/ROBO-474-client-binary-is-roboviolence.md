# ROBO-474: The client binary is `roboviolence`; its CMake target stays `bv2`

- Status: Accepted
- Date: 2026-12-30
- Affects: `game/CMakeLists.txt`, `CMakeLists.txt` (install rules), `packaging/`, `game/src/Paths.cpp`; ROBO-474, ROBO-283 (servers, Docker, deploy), ROBO-049 (signing); amends [0005](0005-runtime-main-data-root.md), [0007](0007-data-root-pref-dir-config-layers.md), [0020](0020-package-and-release-format.md), [0025](0025-client-autotest-mode.md), [0030](0030-app-icon-and-dmg-layout.md), [0031](0031-linux-deb-package.md), [0051](0051-release-symbols-kept-privately-per-tag.md), [ROBO-069](ROBO-069-windows-ci-draws-on-mesa-llvmpipe.md), [ROBO-278](ROBO-278-drop-bv2-asset-compatibility.md) decision 4 (the client binary is renamed before ROBO-283 and not in a commit of its own), [ROBO-378](ROBO-378-linux-app-id-com-roboviolence.md) and [ROBO-380](ROBO-380-package-can-hold-the-art-pack.md)

## Context
- Shortcuts and menu entries said "Robo Violence 2" but started `bv2`, which players met in Task Manager, the install folder, Windows' block messages and the Linux command.
- The owner asked for the player-visible names on 2026-12-30, before the certificate of ROBO-049: a signed program should not change its name afterwards.

## Decision
- The client is `roboviolence.exe`, `/usr/games/roboviolence`, and `Contents/MacOS/roboviolence` in the macOS bundle (`roboviolence.app` in the build tree, `Robo Violence 2.app` in the package). Its Linux data folder is `/usr/share/roboviolence`.
- Only the target's `OUTPUT_NAME` changes. The CMake target `bv2` and `BV2_*` options stay until ROBO-283.
- The installer update that finds `bv2.exe` deletes it and the desktop shortcut, then makes the shortcut again when its task is on. Later updates leave the desktop alone. The Start menu shortcut keeps its name and is overwritten.
- The Inno `AppId`, the macOS bundle ID and the Debian package name stay: updates and saved permissions depend on them.

## Consequences
- A taskbar pin or a shortcut the player made to `bv2.exe` breaks and must be made again. Windows Firewall may ask once more.
- Symbols of releases up to v0.0.9 are under `bv2`, later ones under `roboviolence`.
- Rejected: a `bv2` alias in the packages (keeps the old name visible); renaming the CMake target now (no player sees it, and more CI files change).
