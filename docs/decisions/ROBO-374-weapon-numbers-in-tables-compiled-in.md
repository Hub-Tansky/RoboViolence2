# ROBO-374: Weapon, projectile and pickup numbers live in two tables, compiled in

- Status: Accepted
- Date: 2026-12-24
- Affects: `content/weapons.tsv`, `content/projectiles.tsv`, `game/CMakeLists.txt`, `game/src/GameData.h.in`; ROBO-374; [ADR 0062](0062-asset-packs-mode-modules-client-independent-server.md) R4

## Context
- Weapon numbers were constructor calls written twice, for the client and the dedicated server (`game/src/GameVar.cpp:276`, `:291` now pick their rows). Projectile and pickup numbers were literals.

## Decision
- One row per weapon or projectile; CMake turns each row into a constant in `GameData.h`, as [ADR 0066](0066-game-loads-assets-by-id.md) does for asset ids.
- The flame thrower has two rows, because its spread differs today: 6 on the dedicated server, 10 on the client.

## Consequences
- Changing a number needs a build.
- Rejected: loading the tables at start. It needs a parser and checks for bad files, and a player's edited copy would disagree with the server.
