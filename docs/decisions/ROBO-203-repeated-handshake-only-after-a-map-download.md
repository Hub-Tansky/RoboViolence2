# ROBO-203: The server answers a repeated join handshake only after a map download

- Status: Accepted
- Date: 2026-12-25
- Affects: [docs/protocol.md](../protocol.md) join steps, `Server::recvPacket`; ROBO-203

## Context
- A joined client's `NET_CLSV_GAMEVERSION_ACCEPTED` made the server send the whole join state again: one small message, a large answer, as often as the client liked.
- The real client repeats it once, after a map download, because the state changed while it loaded.

## Decision
The server ignores the repeat unless it has sent that connection the last chunk of a map since the previous answer. One finished download allows one answer.

## Consequences
- The protocol version stays: no released client repeats the handshake at another time.
- Rejected: a flood budget. It still answers repeats nobody needs, and it needs a number to tune.
