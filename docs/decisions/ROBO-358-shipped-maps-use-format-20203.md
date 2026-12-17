# ROBO-358: Ship the game's maps in format 20203, and deploy them to production only after a release that reads it

- Status: Accepted
- Date: 2026-12-17
- Affects: `content/maps/`; amends [ADR 0054](0054-game-ships-its-own-maps.md); ROBO-358

## Context
- The owner re-edited all ten maps with the decoration overrides of [ADR ROBO-289](ROBO-289-automatic-map-decoration-and-faked-lighting.md). The editor saves them as map version 20203 (`game/src/Map.h:80`).
- A client plays the map the server sends, not its own copy (`game/src/Map.cpp:153`).
- v0.0.7 and older read only 20202 and share `GAME_VERSION` 22100, so they pass the version check and then disconnect on "Unknown map version".

## Decision
- `content/maps/` holds the owner's files in 20203, with the wall layout of the previous set: 25 wall cells opened by mistake in the editor are walls again (owner, 2026-12-17).
- Production gets them only once a release built after 2796f3e (v0.0.8 or later) is out. Staging follows `main` as usual.

## Consequences
- Players still on v0.0.7 or older must update to join the public servers after that deploy.
- Rejected: saving the maps as 20202, which drops the decoration overrides; bumping `GAME_VERSION`, which also refuses servers whose maps old clients can read.
