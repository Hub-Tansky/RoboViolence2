# ROBO-495: The master hands out no player or ban lists

- Status: Accepted
- Date: 2026-12-31
- Affects: `masterserver/src/cNetManager.cpp`, `game/src/CMaster.cpp`, `game/src/Console.cpp`, both `cMSstruct.h`; amends [ADR 0034](0034-player-data-retention-and-privacy-policy.md) and [ADR 0038](0038-dead-accounts-hidden-admin-and-ban-secrets-hardened.md); rv2-docs `10-public/console-commands.md`, rv2-website `privacy.html`

## Context
- Any program that connects to the master could read the nicknames and IPs of a public server's last 50 players (`CACHE_LIST_REMOTE`) and of everyone on the shared ban list (`CACHE_BAN_LIST`), without a password.
- ADR 0034 kept the first for shared bans and disclosed it. The owner reversed that on 2026-12-31.

## Decision
- `cachelistremote`, `cachebanremote` and `cachebanned` are gone, with packets 1011, 1019 and 1021 to 1023. The numbers are not reused.
- The master drops these packets from released games (up to v0.0.9) as unknown types: no answer, and the connection stays open. A game server from this version ignores 1019, whichever master sends it.
- `cachelist`, `cacheban`, `cacheunban` and the ban check at join (`CACHE_BANNED`) are unchanged.

## Consequences
- In a released game `cachelistremote` and `cachebanned` get no list, and `cachebanremote` reports an invalid ID.
- An admin bans a player from the server the player was on. The ID for `cacheunban` comes from `master.db` on the master's host ([runbook](../ops/runbook.md#shared-bans)).
- Anyone can still ask the master whether one IP is on the shared ban list (`CACHE_BANNED`); the answer is only yes or no.
- The privacy policy may drop the disclosure only once the live master runs this version.
- Rejected: a password on both requests (ROBO-130): it keeps a way to send players' IPs to other servers, for a rarely used command.
