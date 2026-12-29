# ROBO-426: The TLS proxy names each browser player's address

- Status: Accepted
- Date: 2026-12-28
- Affects: `engine/babonet/src/cTransport.*`, `cServer.*`, `cIncConnection.cpp`; `sv_webSocketProxy`; `packaging/docker/`; amends [ROBO-017](ROBO-017-transport-seam-and-websocket.md); ROBO-426

## Context
- Browser players reach the server through a TLS proxy, so all of them had its address: a ban or an admin lockout of one hit all, and master bans didn't apply.
- The WebSocket port listened on 127.0.0.1, which a proxy in its own container can't reach.

## Decision
- The last address in the handshake's `X-Forwarded-For` becomes the connection's address, before the game sees it. Without the header the proxy's address stays. The proxy must set or append the header itself, as Caddy does: one that passes the client's on lets players choose their address.
- Only the proxy may use the port. With `sv_webSocketProxy` empty it listens on 127.0.0.1, as before. With a host name it listens on every address and drops connections from any other host. The name is looked up for each connection, because a container's address changes.
- An address that isn't IPv4 is refused: the game stores and bans IPv4 only. Give the play host name an A record and no AAAA record.
- The Docker example routes `/play`, `/tdm/play` and `/ffa/play` to port 8081 of each server. Production runs the same file, so the port stays off until the env file sets `BV2_WEBSOCKET_PORT=8081`.

## Consequences
- Bans, admin lockouts and master bans work per browser player, with no change in the game code.
- A program on the server's own machine can still claim any address while `sv_webSocketProxy` is empty.
- The lookup of the proxy's name blocks the game loop, and any client of the proxy, or any host that reaches the port, can cause it, at most once per server update. Docker's own resolver answers it.
- Rejected: the PROXY protocol: Caddy needs extra settings for it, and the admin API already reads `X-Forwarded-For` ([ADR 0015](0015-admin-http-api-behind-tls-proxy.md)).
