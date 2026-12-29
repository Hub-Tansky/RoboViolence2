# ROBO-017: The server's byte stream has a transport seam, with WebSocket beside TCP

- Status: Accepted; the listening address and the players' addresses amended by [ROBO-426](ROBO-426-the-proxy-names-browser-players.md)
- Date: 2026-12-26
- Affects: `engine/babonet/src/cTransport.*`, `cIncConnection.*`, `cServer.*`, `cClient.*`; `sv_webSocketPort`; ROBO-017

## Context
- A browser can open a WebSocket, not a TCP socket. babonet called `send` and `recv` itself.
- The batches, keys and messages of [protocol.md](../protocol.md) are a byte stream and don't depend on what carries it.

## Decision
- `cTransport` carries the server's stream to one client: `Open`, `Send`, `Receive`. `cTcpTransport` is the old behaviour. `cWebSocketTransport` is the server side of RFC 6455, written here: handshake, binary frames, ping. Message borders mean nothing.
- `sv_webSocketPort` (default 0: off) opens a second port for it. The TCP server speaks first, so one port can't tell the two kinds of client apart.
- A WebSocket client has 5 s for the handshake, and no more connections wait than the server has places.
- TLS is Caddy's work, as for the admin API ([ADR 0015](0015-admin-http-api-behind-tls-proxy.md)): `play.example.org { reverse_proxy 127.0.0.1:<sv_webSocketPort> }`. The port listens on 127.0.0.1 only, so Caddy must share the server's network: the containers of `packaging/docker/compose.example.yml` don't.

## Consequences
- Nothing changes for today's clients, and no server opens the port unless told to. The browser client is ROBO-267.
- Behind a proxy every browser player has the proxy's address: a ban or the admin lockout of one hits all, and master bans don't apply to 127.0.0.1. Solve it before a public web server.
- The server doesn't check the page's origin: a game connection carries no cookies or other login of the visitor.
- Rejected: a separate bridge process (websockify): one more thing to run, and every player would have its address even without TLS. A WebSocket library: the server side is 250 lines and needs no TLS.
