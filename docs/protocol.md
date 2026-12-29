# Network protocol

What a client needs to talk to a Robo Violence 2 game server. The message table is generated from `game/src/netPacket.h` and `game/src/PacketCheck.cpp`: after changing either, run `python3 tools/protocol-doc.py` (ctest `protocol_doc` fails on a stale table). LAN discovery and the master server are not covered.

All integers and floats are little endian, structs have no padding.

## Connection

TCP, default port 3333. With `sv_webSocketPort` set, the server also takes WebSocket clients there (only from its TLS proxy, whose `X-Forwarded-For` names the client, ADR ROBO-426): the same byte stream in binary messages, whose borders mean nothing (ADR ROBO-017).

1. The server sends 37 bytes: 33 bytes to ignore, then `uint32` packet counter.
2. From then on both sides send batches: `RND1`, a 4-character key, `uint8` number of messages (at least 1), then the messages.
3. Each message is `uint16` payload size, `uint16` message id, payload.
4. Each direction counts its batches, starting at the packet counter plus 1. The key is characters 1, 3, 5 and 7 (from 0) of the hex MD5 of that number written in decimal. A wrong key closes the connection.

## Join

1. The server sends `NET_SVCL_NEWPLAYER` to everyone. The first one you receive is yours: `newPlayerID` is your `playerID` (your slot, 0 to 31) and `baboNetID` your `babonetID` (your connection). `NET_SVCL_JOIN_CHALLENGE` and `NET_SVCL_GAMEVERSION` follow. The version must equal yours: `GAME_VERSION_CL` in `game/src/Client.h`.
2. Answer with `NET_CLSV_GAMEVERSION_ACCEPTED` within 10 seconds. `proof` is HMAC-SHA256 with the join password as key over `join`, a zero byte and the challenge nonce. A server without a password ignores it. Until the proof passes, the server accepts only this message, `NET_CLSV_SVCL_PLAYER_INFO` and `NET_CLSV_PONG`. After it, `NET_CLSV_ADMIN_REQUEST` proves the admin name and password the same way, with the labels `admin user` and `admin password`.
3. Send `NET_CLSV_SVCL_PLAYER_INFO` with your name. Leave `password` zero: it travels unprotected. After the version answer you may send `NET_CLSV_CAPABILITIES`: a sum of the `CAPABILITY_*` bits in `game/src/netPacket.h` you understand. The server sends the messages they name only to clients that announced them (ADR ROBO-137).
4. The server sends the game's state: server info, game state, `sv_` variables, players, projectiles and, in CTF, flags. If you lack the map, send `NET_CLSV_MAP_REQUEST` (a new request ends the download in progress), collect `NET_SVCL_MAP_CHUNK` until one has `size` 0, then send `NET_CLSV_GAMEVERSION_ACCEPTED` again for fresh state. The server ignores any other repeat.
5. Ask for a team with `NET_CLSV_SVCL_TEAM_REQUEST`, then spawn with `NET_CLSV_SPAWN_REQUEST`. `NET_SVCL_PLAYER_SPAWN` answers with the position.
6. Answer every `NET_SVCL_PING` with `NET_CLSV_PONG`.

The server drops a message of the wrong size or unknown id, and replaces the `playerID` you send with your own slot. While alive, a client sends its own position in `NET_CLSV_SVCL_PLAYER_COORD_FRAME`, with its `babonetID` and a `frameID` that rises by 30 a second, at up to 3.25 map units per second (more can get it kicked). `NET_SVCL_POSITION_CORRECTION` (capability 1) refuses a position: stand where it says, without speed. The server decides hits, damage, flags and score.

## Values

| Field | Meaning |
|---|---|
| `int16` positions, `p1`, `p2`, `mousePos` | map units times 100, except `p2` below; times 10 in `NET_SVCL_PLAYER_SPAWN` and `NET_SVCL_CREATE_MINIBOT` |
| `p2` in `NET_CLSV_PLAYER_SHOOT` | unit direction of the shot times 100; in `NET_SVCL_PLAYER_SHOOT` it is the end point |
| `uint8` position in `NET_SVCL_PLAY_SOUND` | whole map units |
| `redDecal`, `greenDecal`, `blueDecal` | the player's three colours, each RGB from 0 to 255; the ball shows only `redDecal` (ADR ROBO-285) |
| `camPosZ` | camera height in whole map units, normally 7; the server may kick for 9 or more without a sniper rifle |
| `vel` | signed bytes, units per second times 10. For a rocket, grenade or molotov in `NET_CLSV_SVCL_PLAYER_PROJECTILE`, the launch direction times 10; the receiver multiplies it by 2.5, 5 or 6, then adds 5 (grenade) or 2 (molotov) upwards. At join, these three carry the launch value that gives their current velocity; other projectiles carry their current velocity |
| `projectileType` | `PROJECTILE_*` in `game/src/Weapon.h`; it identifies the projectile |
| `life`, and `damage` in `NET_SVCL_PLAYER_HIT` | remaining life: 1 is full, 0 or less is dead |
| `normal` in `NET_SVCL_PLAYER_SHOOT` | signed bytes, times 120 |
| Teams | -1 spectator, 0 blue, 1 red, 2 auto-assign (request only); chat `teamID` -2 is everyone |
| `gameType` | 0 deathmatch, 1 team deathmatch, 2 capture the flag, 3 `GAME_TYPE_SND` |
| Player `status` | 0 alive, 1 dead, 2 loading |
| `weaponID`, `meleeID` | `WEAPON_*` in `game/src/GameVar.h`; projectiles sent at join also use -2 flame, -1 life pack or dropped item; a dropped weapon then has its weapon id in `playerID` |
| `newState` in `NET_SVCL_GAME_STATE` | -1 playing; the others are in `game/src/Game.h` |
| Flags | `flagID` 0 blue, 1 red; state -3 admin score (followed by -2), -2 at its base, -1 dropped, otherwise the carrier's `playerID` |

## Messages

<!-- messages: generated by tools/protocol-doc.py -->
| Id | Message | To | Bytes | Fields, in wire order |
|---|---|---|---|---|
| 1 | `NET_CLSV_PONG` | server | 1 | `int8 playerID` |
| 2 | `NET_CLSV_SPAWN_REQUEST` | server | 19 | `int8 playerID`, `int8 weaponID`, `int8 meleeID`, `char[7] skin`, `uint8[3] redDecal`, `uint8[3] greenDecal`, `uint8[3] blueDecal` |
| 3 | `NET_CLSV_PLAYER_SHOOT` | server | 15 | `int8 playerID`, `int8 weaponID`, `int8 nuzzleID`, `int16[3] p1`, `int16[3] p2` |
| 4 | `NET_CLSV_GAMEVERSION_ACCEPTED` | server | 33 | `int8 playerID`, `uint8[32] proof` |
| 5 | `NET_CLSV_PICKUP_REQUEST` | server | 1 | `int8 playerID` |
| 6 | `NET_CLSV_ADMIN_REQUEST` | server | 64 | `uint8[32] login`, `uint8[32] password` |
| 7 | `NET_CLSV_VOTE` | server | 2 | `bool value`, `int8 playerID` |
| 8 | `NET_CLSV_MAP_LIST_REQUEST` | server | 2 | `int8 playerID`, `bool all` |
| 9 | `NET_CLSV_CAPABILITIES` | server | 4 | `uint32 capabilities` |
| 101 | `NET_SVCL_NEWPLAYER` | client | 5 | `int8 newPlayerID`, `int32 baboNetID` |
| 102 | `NET_SVCL_SERVER_INFO` | client | 29 | `int32 mapSeed`, `char[16] mapName`, `int8 gameType`, `int16 blueScore`, `int16 redScore`, `int16 blueWin`, `int16 redWin` |
| 104 | `NET_SVCL_PLAYER_DISCONNECT` | client | 1 | `int8 playerID` |
| 105 | `NET_SVCL_PLAYER_ENUM_STATE` | client | 92 | `int8 playerID`, `char[32] playerName`, `int8 teamID`, `int8 status`, `int16 kills`, `int16 deaths`, `int16 score`, `int16 returns`, `int16 flagAttempts`, `int16 damage`, `float life`, `float dmg`, `int8 weaponID`, `char[16] playerIP`, `int32 babonetID`, `char[7] skin`, `uint8[3] redDecal`, `uint8[3] greenDecal`, `uint8[3] blueDecal` |
| 106 | `NET_SVCL_PING` | client | 1 | `int8 playerID` |
| 107 | `NET_SVCL_PLAYER_PING` | client | 3 | `int8 playerID`, `int16 ping` |
| 108 | `NET_SVCL_PLAYER_SPAWN` | client | 25 | `int8 playerID`, `int8 weaponID`, `int8 meleeID`, `int16[3] position`, `char[7] skin`, `uint8[3] redDecal`, `uint8[3] greenDecal`, `uint8[3] blueDecal` |
| 109 | `NET_SVCL_SV_CHANGE` | client | 80 | `char[80] svChange` |
| 110 | `NET_SVCL_PLAYER_SHOOT` | client | 19 | `int8 playerID`, `int8 hitPlayerID`, `int8 nuzzleID`, `int8 weaponID`, `int16[3] p1`, `int16[3] p2`, `char[3] normal` |
| 111 | `NET_SVCL_DELETE_PROJECTILE` | client | 4 | `int32 projectileID` |
| 112 | `NET_SVCL_PROJECTILE_COORD_FRAME` | client | 19 | `int32 uniqueID`, `int16 projectileID`, `int32 frameID`, `int16[3] position`, `char[3] vel` |
| 113 | `NET_SVCL_EXPLOSION` | client | 29 | `float[3] position`, `float[3] normal`, `float radius`, `int8 playerID` |
| 114 | `NET_SVCL_PLAYER_HIT` | client | 10 | `int8 playerID`, `int8 fromID`, `int8 weaponID`, `float damage`, `char[3] vel` |
| 115 | `NET_SVCL_PLAY_SOUND` | server, client | 6 | `int8 soundID`, `uint8 volume`, `int8 range`, `uint8[3] position` |
| 116 | `NET_SVCL_GAMEVERSION` | client | 4 | `uint32 gameVersion` |
| 117 | `NET_SVCL_SYNCHRONIZE_TIMER` | client | 12 | `int32 frameID`, `float gameTimeLeft`, `float roundTimeLeft` |
| 118 | `NET_SVCL_CHANGE_FLAG_STATE` | client | 3 | `int8 flagID`, `int8 newFlagState`, `int8 playerID` |
| 119 | `NET_SVCL_DROP_FLAG` | client | 13 | `int8 flagID`, `float[3] position` |
| 120 | `NET_SVCL_FLAG_ENUM` | client | 26 | `int8[2] flagState`, `float[3] positionBlue`, `float[3] positionRed` |
| 121 | `NET_SVCL_GAME_STATE` | client | 2 | `int8 newState`, `int8 reInit` |
| 122 | `NET_SVCL_CHANGE_GAME_TYPE` | client | 1 | `int8 newGameType` |
| 123 | `NET_SVCL_MAP_CHANGE` | client | 17 | `char[16] mapName`, `int8 gameType` |
| 124 | `NET_SVCL_PICKUP_ITEM` | client | 3 | `int8 playerID`, `int8 itemType`, `int8 itemFlag` |
| 125 | `NET_SVCL_FLAME_STICK_TO_PLAYER` | client | 3 | `int16 projectileID`, `int8 playerID` |
| 126 | `NET_SVCL_CONSOLE` | server, client | 1+ | text |
| 127 | `NET_SVCL_ADMIN_ACCEPTED` | client | 0 | none |
| 128 | `NET_SVCL_AUTOBALANCE` | client | 0 | none |
| 130 | `NET_SVCL_UPDATE_VOTE` | client | 2 | `int8 nbYes`, `int8 nbNo` |
| 131 | `NET_SVCL_VOTE_RESULT` | client | 1 | `bool passed` |
| 132 | `NET_SVCL_MSG` | client | 132 | `int8 msgDest`, `int8 teamID`, `char[130] message` |
| 133 | `NET_SVCL_PLAYER_UPDATE_STATS` | client | 15 | `int8 playerID`, `int16 kills`, `int16 deaths`, `int16 score`, `int16 returns`, `int16 flagAttempts`, `float timePlayedCurGame` |
| 134 | `NET_SVCL_JOIN_CHALLENGE` | client | 16 | `uint8[16] nonce` |
| 135 | `NET_SVCL_TEXT` | client | 248 | `char[32] key`, `char[12] arg0Name`, `char[32] arg0Value`, `char[12] arg1Name`, `char[32] arg1Value`, `char[128] fallback` |
| 136 | `NET_SVCL_POSITION_CORRECTION` | client | 4 | `int16[2] position` |
| 201 | `NET_CLSV_SVCL_PLAYER_INFO` | server, client | 102 | `int8 playerID`, `char[16] playerIP`, `char[32] playerName`, `char[21] username`, `char[32] password` |
| 202 | `NET_CLSV_SVCL_CHAT` | server, client | 131 | `int8 teamID`, `char[130] message` |
| 203 | `NET_CLSV_SVCL_TEAM_REQUEST` | server, client | 2 | `int8 playerID`, `int8 teamRequested` |
| 204 | `NET_CLSV_SVCL_PLAYER_COORD_FRAME` | server, client | 28 | `int8 playerID`, `int32 frameID`, `int16[3] position`, `char[3] vel`, `int16[3] mousePos`, `int32 babonetID`, `int32 camPosZ` |
| 205 | `NET_CLSV_SVCL_PLAYER_CHANGE_NAME` | server, client | 33 | `int8 playerID`, `char[32] playerName` |
| 206 | `NET_CLSV_SVCL_PLAYER_PROJECTILE` | server, client | 17 | `int8 playerID`, `int8 weaponID`, `int8 nuzzleID`, `int8 projectileType`, `int16[3] position`, `char[3] vel`, `int32 uniqueID` |
| 207 | `NET_CLSV_SVCL_PLAYER_SHOOT_MELEE` | server, client | 1 | `int8 playerID` |
| 208 | `NET_CLSV_SVCL_VOTE_REQUEST` | server, client | 81 | `char[80] vote`, `int8 playerID` |
| 209 | `NET_CLSV_MAP_REQUEST` | server | 20 | `char[16] mapName`, `uint32 uniqueClientID` |
| 210 | `NET_SVCL_MAP_CHUNK` | client | 252 | `uint16 size`, `char[250] data` |
| 211 | `NET_SVCL_MAP_LIST` | client | 16 | `char[16] mapName` |
| 212 | `NET_CLSV_SVCL_PLAYER_UPDATE_SKIN` | server, client | 17 | `int8 playerID`, `char[7] skin`, `uint8[3] redDecal`, `uint8[3] greenDecal`, `uint8[3] blueDecal` |
| 1001 | `NET_SVCL_CREATE_MINIBOT` | client | 13 | `int8 playerID`, `int16[3] position`, `int16[3] mousePos` |
| 1002 | `NET_SVCL_MINIBOT_COORD_FRAME` | client | 24 | `int8 playerID`, `int32 frameID`, `int16[3] position`, `char[3] vel`, `int16[3] mousePos`, `int32 babonetID` |
<!-- end messages -->
