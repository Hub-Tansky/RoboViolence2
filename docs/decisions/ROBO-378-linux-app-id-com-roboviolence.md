# ROBO-378: Use `com.roboviolence.RoboViolence2` as the Linux app ID

- Status: Accepted (amended by [ROBO-474](ROBO-474-client-binary-is-roboviolence.md): the client binary is `roboviolence`)
- Date: 2026-12-24
- Affects: `packaging/linux/`, `packaging/icons/hicolor/`, `packaging/make_deb.py`, `engine/zeven/src/dkw.cpp`; ROBO-378, ROBO-052 (Flathub); owner 2026-12-24; amends [ADR 0008](0008-display-name-robo-violence-2.md) and [ADR 0030](0030-app-icon-and-dmg-layout.md)

## Context
- Flathub derives a domain from the app ID and checks that the project controls it ([requirements](https://docs.flathub.org/docs/for-app-authors/requirements)). `org.roboviolence.bv2` gives roboviolence.org; the project uses roboviolence.com.
- A Flatpak exports only a `.desktop` file and icons named after its ID.
- An app ID can't be renamed on Flathub without publishing a second app and moving players to it.

## Decision
- The ID is `com.roboviolence.RoboViolence2`. The `.desktop` file, its `Icon=` and `StartupWMClass=`, the hicolor icons and the SDL app ID all use it, in every Linux package. `tests/test_app_name.py` and `tests/test_app_icon.py` (icon files) fail when they differ.
- The macOS bundle ID stays `org.roboviolence.bv2`: macOS keys saved permissions to it, and no store checks it today.
- The Debian package name, the binaries and the Windows and macOS icon files keep their names.

## Consequences
- After a `.deb` upgrade a launcher pinned to a dock or desktop points at the removed `roboviolence2.desktop` and must be pinned again.
- Rejected: `.bv2` as the last part (a legacy name, and the ID is permanent); renaming files only inside the Flatpak (two layouts to keep in step).
