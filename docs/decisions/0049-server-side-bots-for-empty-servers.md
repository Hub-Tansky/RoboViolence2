# 0049: Server-side bots fill empty servers to a target population

- Status: Accepted (amended by [ROBO-338](ROBO-338-bots-are-never-pushed-to-a-stop.md))
- Date: 2026-11-10
- Affects: ROBO-123, `game/src/Bot.*`, `game/src/BotRoster.*`, `game/src/Server.cpp`, `game/src/Game.cpp`, `game/src/CMaster.cpp`, `game/src/AdminApi.cpp`, `tools/staging/deploy.sh`, `packaging/docker/compose.example.yml`

## Context
- New players find the public CTF and TDM servers empty and leave. BV2 has no bots.
- BaboViolent/babo-dedicated-server (Rust, GPL-3) has bots in `server/src/game/bots.rs` (commit 7c7d05c): utility-scored states, six CTF roles, tile navigation with stuck recovery, human-like aim, tuned against a headless simulation.
- Clients must not change: v0.0.2+ clients are in players' hands, and a protocol bump is a hard cut (release channel decision 2026-10-20).

## Decision
- **Bots run in the game server** (C++, a port of `bots.rs`). A bot is a player slot with `Player::isBot` and no connection (babonetID `Server::BOT_BABONET_ID + slot`). Each frame its brain decides, and it sends the same messages a client sends (team, spawn, coord frame, shoot, projectile, melee) through `Server::recvPacket`, so `checkPacket` and the validator apply to bots as to humans. Nothing is sent to a bot's babonetID.
- **`sv_bots` is a target population**: humans on blue or red plus bots = `sv_bots`, so each human who joins a team replaces one bot (never a flag carrier). A connecting or spectating human replaces none but takes a slot, and one slot below `sv_maxPlayer` stays free. Bots fill the smaller team first. `sv_bots` changes live (console, admin API); bots stay through map changes. Rules: `bots::wanted` (`BotRoster.cpp`).
- **Bots count as players** in the browser row and LAN broadcast (`nbPlayer`), so `sv_bots 8` shows 8/10 with or without humans. `Game::countPlayers()` returns humans and bots separately, so a later UI can show them apart. Names end in ` [bot]` (the tag in cyan, colour byte `\x3`, ROBO-220) and come from `content/bots/names.txt`; a new bot takes a random name no bot has, so the whole list shows over time (the roster index still picks the gun); ping shows 0.
- Bots have user id 0, so nothing goes to stats or accounts; votes skip them.
- Difficulty is fixed constants in `bots::Tuning` plus per-slot variation, as in `bots.rs`. No skill cvar yet.
- Hosts enable them through the environment: `BV2_SV_BOTS=8` in each host's env file (`/etc/rv2-<label>.env`; compose default 0), staging first, then prod. Not the launch scripts, which tests, the e2e run and client-hosted games also execute.
- `bot_sim` (tests) plays a seeded bots-only match and fails CI when CTF has no capture, TDM or FFA no kill, or a bot stands still over 10 s (in CTF: away from its goal).

## Consequences
- A bot an admin moves to spectator asks to rejoin its team once a second. With teams closed (`rejectallplayers`) bots wait in spectator and still count in the browser.
- The staging deploy waits for 0 humans (`/status` line `humans N`), not 0 players, or bots would block every deploy.
- A bot costs one player slot and a little CPU per frame (perception every 0.08 s, a BFS on the tile grid when the straight line is blocked).
- Deviation from `bots.rs`: a retreating bot whose escape point resolves to where it stands fights back instead of holding still. The walled placeholder arenas corner bots; `bots.rs`'s maps rarely did.
- Deviations from `bots.rs` (ROBO-332): a carrier keeps its route to the pod unless another scores `carrierRouteHysteresis` better (Rig and Relay carriers swapped routes every frame and froze); a team whose own flag is carried off gives the carrier no escorts, so free bots intercept (ThunderWorld stalemate); a bot off its tile centre centres before a move that would clip a wall corner (GrimSiege); a goal on a wall keeps its resolved open tile unless another is `resolvedGoalSlack` closer (DirtyTroll); of equally short routes the last waypoint's first step wins (RuinDome defenders); stuck recovery steps relative to the next waypoint, not the straight line to the goal (RuinDome carriers stood 500+ s).
- Deviation from `bots.rs` (ROBO-347): about a quarter of a team defends (`defenderShare`), not a third. With 4 bots a team, 2 defenders plus a pod-side spawn killed most carriers near the enemy pod: Rig scored 1.5 captures an hour and 12 of 40 runs scored none. With 1 defender Rig scores 6.7 an hour and no run of 40 scores none.
- Outside CTF a bot with no target and no memory heads for the nearest live enemy, seen or not, as `bots.rs` does (`hunt_target`, line 1121): on an empty-ish server it finds the human instead of wandering.
- Bots see positions the server sees, not what a client would render, and never miss a sound. Tuning stays in one struct to adjust after playtests.
- Rejected: an external bot process connecting as a client. It needs the join handshake, a password, the network path and a slot on the master's view of the server, for no gain.
- Rejected: bots excluded from `nbPlayer`. The owner wants the browser to show a full-looking server (ROBO-123, Q8).
