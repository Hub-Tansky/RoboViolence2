# ROBO-449: UDP limits over all peers, and LAN games only from the LAN port

- Status: Accepted
- Date: 2026-12-29
- Affects: `engine/babonet/src/cPeer.*`, `cPeer2Peer.cpp`, `game/src/CMaster.*`; ROBO-449

## Context

[ADR ROBO-411](ROBO-411-udp-peer-limits.md) sets limits for each peer. This record adds the shared ones.

## Decision

- All peers together hold at most 1024 received packets. The next packet in order still gets in, and LAN packets have only their own limit of 128.
- `bb_peerUpdate` returns no error for a send that fails: safe packets are sent again later, unsafe ones are lost.
- The server browser takes LAN games only from the LAN port, at most 64 per list request.

## Consequences

- A numbered packet dropped at the limit is repeated by its sender, as in ADR ROBO-411.
- LAN games past 64 are not listed until the next Refresh.
- Rejected: a limit in `CLobby`: LAN games would then take the master's places.
