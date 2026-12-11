# ROBO-322: server texts players see travel as language keys

- Status: Accepted
- Date: 2026-12-11
- Affects: [ADR 0011](0011-gettext-po-translations.md), [ADR 0062](0062-asset-packs-mode-modules-client-independent-server.md) (protocol)

## Context
- The server sent three player-visible chat lines as English sentences (ping limit, two anti-cheat kicks); a translated client showed them in English. `tools/lang-literals-allow.txt` held them until this item.
- Client and server must have the same `GAME_VERSION`; a client drops a message type it doesn't know (`checkServerPacket`, logged once).

## Decision
- New message `NET_SVCL_TEXT` (135, `game/src/netPacket.h`): an `en.pot` key (`lang_server_*`), two named arguments and the server's English text with the arguments filled in. `Server::sendText` sends it, to one player or everyone, and logs the English in the server console.
- `game/src/ServerText.h`: `make` fills the fallback from the server's own `main/languages/en.pot` (the dedicated server now builds `Lang.cpp`); `render` gives the client's text for a `lang_server_*` key it knows, else the carried English. Argument values are substituted once, so a `{x}` in a player name stays text.
- `servertext::write`/`read` move it field by field (ADR 0062 R5). No `tests/corpus/` sample: the corpus holds the types the server accepts (`tests/test_packet_hygiene.cpp` checks each passes `Server::checkPacket`), and the server drops this one like any type without a client rule; `test_server_text` covers the client's wire check and the read of malformed bytes.
- The client shows it as a chat line, `lang_server_says` ("Server: {text}").
- No `GAME_VERSION` bump: no existing struct changed. A new client on an old server still gets the old English chat lines; an old client on a new server drops the new message and misses those three lines (rare: ping limit and kicks). A key a client lacks (a newer server adding one) shows the English fallback.
- Stays English: console and admin output, the `Anti-cheat warning` console line, the operator's `sv_joinMessage` text and the anti-cheat rule ids inside `lang_server_kickedAntiCheat` (`{reason}`, e.g. `speed`).

## Consequences
- New server texts players see: add a `lang_server_*` key with a `#.` comment and call `sendText`; never `sayall`/`sayid` with literal text.
- The weapon-kick line no longer says primary or melee (the server console log does), and drops the gendered "his".
- Rejected: numeric ids (a client needs the same table; keys are self-describing and fall back cleanly); a version bump (every old client would be locked out for three chat lines).
