# ROBO-338: Other players bend a bot's way, never stop it

- Status: Accepted; random numbers amended by [ROBO-012](ROBO-012-headless-rules-player-commands-seeded-random.md)
- Date: 2026-12-24
- Affects: `game/src/Bot.cpp`, `game/src/Bot.h`, `game/src/Game.cpp`, `game/src/main.cpp`, `tests/test_bots.cpp`; ROBO-338; adds deviations from `bots.rs` to [ADR 0049](0049-server-side-bots-for-empty-servers.md)

## Context
- `bot_sim` failed at random on RuinDome and ThunderWorld: bots stood still for 11 to 331 s (limit 10 s). 2 of 220 one-hour matches with different seeds reproduced it.
- Separation pushed a bot away from its neighbours as hard as it walked. A carrier stood behind its two escorts (ThunderWorld 25.3,20.0) and a defender beside waiting teammates at a wall corner (RuinDome 19.9,14.3 and 12.1,14.3).
- On RuinDome the teammates waited because the flag had dropped against a wall (20.31,14.30). The bots went to the tile's centre, 0.28 away, and a flag is returned from 0.25.
- A hurt bot 1 tile from cover ran for it, counted as cornered below 1 tile, turned to fight, and so on every frame (ThunderWorld 15.5,5.5).
- `Game::createMap` seeded `rand()` from the clock, so runs of one seed differed after the first game (15 min).

## Decision
- Separation adds at most `Tuning::separationShare` (0.3) of the bot's step while it is on its way.
- A goal is kept when a player fits on it (radius 0.24: positions travel in whole centimetres), not only with 0.05 to spare.
- Only a bot without cover in reach counts as cornered.
- A map change no longer reseeds `rand()`: the client seeds it at start and a server in `Server::host`. babonet still reseeds on each incoming connection (`engine/babonet/src/cIncConnection.cpp:148`); bots have none. `bot_sim` with one seed then plays the same match every run of a build; compilers and platforms still differ (`rand`, float rounding).

## Consequences
- 524 one-hour matches with different seeds on all six CTF maps: none fails, the longest stand is 7 s.
- Teammates overlap more: one is within half a unit 1 to 3% of the time, before under 1%.
- Hurt bots hide: 5 s after seeing an enemy 36% are still in its sight, before 82%.
- Rejected: a cap of 0.5 (92 of 26,506 random spots blocked instead of 8, by `test_bots`' check); also no separation at wall corners (2 instead of 8, not worth the extra state); a higher `MAX_STUCK_SECONDS`, which hides the bug.
