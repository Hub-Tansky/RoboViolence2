# ROBO-411: the UDP layer limits peers and waiting packets

Status: Accepted (2026-12-28)

## Context

A datagram from a new address adds a peer that lives for about 5 s, and a peer kept every packet that arrived out of order. Neither had a limit.

## Decision

- At most 128 peers from datagrams, at most 32 of them from one address. A new peer past a limit is refused.
- A peer holds at most 128 received packets, plus the next one in order.
- At most one LAN broadcast of each type waits to be sent.
- `TYPE_PEER` packets, which name other peers, are ignored: nothing sends them.

## Consequences

- One address can't stop other players' server-browser pings. Many addresses at once still can, for as long as they keep sending; memory stays bounded.
- More than 32 players behind one address who refresh their server list within 5 s see some pings at the 1000 ms cap.

## Rejected

- Evicting the oldest peer: a flood would then remove real pings before they are answered.
