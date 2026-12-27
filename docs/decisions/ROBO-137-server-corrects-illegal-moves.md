# ROBO-137: The server corrects illegal moves, for clients that say they understand it

- Status: Accepted
- Date: 2026-12-26
- Affects: `game/src/ServerValidator.*`, `game/src/ServerRecv.cpp`, `game/src/ClientRecv.cpp`, `game/src/WireFields.h`, `game/src/netPacket.h`; ROBO-137, ROBO-017

## Context
- Clients own their position. The movement rules (teleport, wall, path speed) could only log, score and kick, because nothing could put a player back.
- Released clients (protocol 22100) must keep working with new servers and the other way round. The one version number can't say "the same, plus one message".

## Decision
- Owner decision 2026-12-26: clients keep moving themselves; the server refuses an illegal position. It doesn't simulate every move.
- At `sv_antiCheat 2` a refused position becomes the player's last good one, or where the 3 s window began for path speed. The server uses that one, sends it to everyone, and sends the client back with `NET_SVCL_POSITION_CORRECTION`.
- Frames the client sent before it heard of a spawn or a correction (its ping plus 0.5 s) are held without a point.
- `NET_CLSV_CAPABILITIES` carries bits for what a client understands beyond 22100. A server sends a newer message only to a client that announced its bit. An older server drops the announcement, and an older client never sends it. `GAME_VERSION` stays.
- New messages are written and read field by field (`WireFields.h`). The older ones keep their structs, whose bytes [protocol.md](../protocol.md) fixes.

## Consequences
- `sv_antiCheat` stays 1 (log only) by default and on production. Turning on 2 is the owner's step, after a look at the logs.
- A client that doesn't announce the capability is only scored and kicked, as before, except that a position off the map is moved to its edge at every `sv_antiCheat` level (`Map::clamp`, ROBO-425). Closing that needs a new minimum version.
- Knockback breaks the speed limit, so as before no move counts as a teleport for 2 s after a hit, and a 3 s window with a hit in it isn't checked for path speed.
- The server doesn't announce its own capabilities: no client needs to know yet.
- Rejected: the server simulating each move from commands. It needs client prediction and a new version for every client.
