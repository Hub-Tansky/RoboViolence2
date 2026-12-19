# ROBO-360: The server sends player positions every tick

- Status: Accepted
- Date: 2026-12-19
- Affects: `Server::update`, `Server::sendCoordFrame`, cvar `sv_positionEveryTick`; ROBO-360

## Context
- BV2 sent each human the other players' positions every max(avgPing, `sv_minSendInterval` + players / 8) ticks. RV2 counts bots as players, so a server with one human and seven bots sent 10 per second (15 with seven slots). Clients draw a ball smoothed over the gap between updates, so a bigger gap means a ball drawn further behind where the server tests hits.
- An offline model with eight slots (rv2-docs ROBO-360) put the drawn ball 0.376 units behind the server at the legacy rate and 0.189 at 30 per second; the hit sphere's radius is 0.25.

## Decision
- While a round is playing, each human gets every other living player's position every 30 Hz tick, bots included, whatever the population or its ping. A human whose heartbeat has gone unanswered for over 30 ticks gets none, as before.
- Minibot positions, ping reports and timer sync keep the legacy schedule. Client and bot input rates, validation, interpolation and packet formats are unchanged.
- `sv_positionEveryTick false` restores the legacy schedule for positions without a new build.

## Consequences
- Position data per human: 30 × (players − 1) × 32 bytes (28-byte message, 4-byte header) on TCP, 14.4 KB/s at 16 players. Babonet sends one batch of at least 1000 bytes per client per `bb_serverUpdate`, twice per tick, so up to about 28 other players fit in the tick's closing flush; more spill into the next tick's opening flush.
- On by default (owner decision 2026-12-19). The live measurements (arrivals, queue depth, traffic, tick time) are a post-deploy ROBO-360 criterion; `sv_positionEveryTick false` restores the BV2 schedule if they are worse.
