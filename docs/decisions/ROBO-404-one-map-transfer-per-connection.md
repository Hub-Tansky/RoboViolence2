# ROBO-404: one map transfer per connection

- Status: Accepted
- Date: 2026-12-28
- Affects: [protocol.md](../protocol.md) join step 4, `Server::recvPacket`; ROBO-404

## Context

Every map request added a download, without a limit. Downloads share `sv_maxUploadRate` in list order.

## Decision

A new map request ends the connection's running download and goes to the back of the list. A connection that closes keeps none.

## Consequences

- Rejected: Ignore a request while a download runs: a client that needs another map after a map change would wait for the old one.
- Rejected: Keep the place in the list: repeated requests would hold the front.
