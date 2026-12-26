# ROBO-012: Movement in the rules, player commands and one random generator per game

- Status: Accepted
- Date: 2026-12-26
- Affects: `game/src/Player*`, `game/src/PlayerCommand.h`, `game/src/Random.h`, `game/src/Game.*`, `game/src/Map.*`, `tests/test_sim_core.cpp`; ROBO-012; replaces the random number part of [ROBO-338](ROBO-338-bots-are-never-pushed-to-a-stop.md)

## Context
- The headless server library already ran maps, weapons, projectiles, modes and spawning without rendering, audio or a real network (`tests/harness/`). Only the players' own movement was client code, and it read the keyboard itself.
- The rules drew from the process-wide `rand()`, which babonet reseeds on each connection and which differs per platform.

## Decision
- A client turns its input devices into a `PlayerCommand` (`Player::readCommand`). `Player::advance`, `accelerate`, `limitSpeed` and `Game::collide` are the movement rules, compiled into the server too.
- A respawn click and the random weapon mode's pick stay outside both: they reach the server as a spawn request, an input like any other.
- Clients still move themselves and the server still takes their positions: nothing on the wire or in play changes.
- The rules draw from `Game::random` (`std::mt19937`, seeded by the OS). Effects that only a client draws keep `rand()`.
- A match is its seed and its inputs. `tests/test_sim_core.cpp` records one and replays it in a new process.

## Consequences
- `PlayerCommand` has no tick number: nothing reads one until commands go over the wire.
- The rules still send messages through babonet's functions, which tests replace; the seam is ROBO-017.
- A replay needs the same build: float rounding differs between compilers.
- Rejected for now: a recording feature in the server, and moving the remaining client drawing and sound out of `Game`, `Player` and `Weapon` behind events. Nothing needs them yet, and `CONSOLE` already leaves them out of the server.
