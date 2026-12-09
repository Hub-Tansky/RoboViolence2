# ROBO-281: The user folder is RoboViolence, copied once from BaboViolent2/bv2

- Status: Accepted
- Date: 2026-12-09
- Affects: [0007](0007-data-root-pref-dir-config-layers.md) (pref dir and config file name), [ROBO-260](ROBO-260-art-pack-downloads-beside-the-gpl-game.md) (art pack folder); follows [ROBO-278](ROBO-278-drop-bv2-asset-compatibility.md) decision 4

## Context
- Owner, 2026-11-27: the user folder is the only rename done now (ROBO-278). Players of v0.0.1 to v0.0.6 have settings, binds and maps in `BaboViolent2/bv2/`.
- SDL3 advises never changing the app folder name once chosen (https://wiki.libsdl.org/SDL3/SDL_GetPrefPath). Roaming profiles copy `%APPDATA%`, so large data belongs in `%LOCALAPPDATA%`.
- Servers set `BV2_PREF_DIR` (`/var/lib/bv2` volumes) and keep settings in its `bv2.cfg`.

## Decision
- User folder: `%APPDATA%\RoboViolence\`, `~/Library/Application Support/RoboViolence/`, `$XDG_DATA_HOME/RoboViolence/` (default `~/.local/share/`). Today's `bv2/` files sit directly in it; `bv2.cfg` and `bv2.db` become `roboviolence.cfg` and `roboviolence.db`.
- Art pack: `assets/` in the user folder; Windows `%LOCALAPPDATA%\RoboViolence\assets\`; `<BV2_PREF_DIR>/assets` with the override.
- One-time copy (`bv2::migrateUserFolder`, `game/src/Paths.cpp`): when the new folder doesn't exist and `BaboViolent2/bv2/` does, copy (never move) into `RoboViolence.partial`, rename the config and database, write `migrated-from.txt` (old path, date), rename into place, print one line and append it to `migration.log` in the new folder (also on failure). `robo_art/` is copied to `assets/` only when its `VERSION` is this build's pin; otherwise the art downloads fresh. `original/` is not copied and stays where it is until ROBO-279 removes its use. A failure removes the `.partial` folder and the game starts on defaults.
- An old `bv2.cfg` or `bv2.db` in a pref dir without the new name (servers' `BV2_PREF_DIR` volumes) is copied to the new name at start, so server settings survive without a deploy step.
- `BV2_PREF_DIR` keeps its name and meaning (ROBO-282 renames it); with it set, nothing is migrated. Screenshots stay in the user folder until ROBO-286.

## Consequences
- The old folder stays untouched, so an older build still runs on it; deleting it is a later item.
- The trigger is "new folder missing", so a player who started a new build before the old folder existed never migrates; `migrated-from.txt` records what happened.
- Rejected: moving the folder (breaks older builds); keeping `bv2.cfg` (owner chose `roboviolence.cfg`).
