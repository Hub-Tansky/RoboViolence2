# babonet

Networking library: TCP (with optional UDP) client/server, a UDP peer-to-peer manager, async DNS and a thread wrapper.

- **API:** `include/baboNet.h`, prefix `bb_*` (`bb_serverCreate`, `bb_serverSend`, `bb_clientConnect`, ...). `include/CThread.h` (thread wrapper), `include/md5class.h` (`CMD5`, hex MD5), `include/cMSstruct.h` (master-server protocol structs). `bb_serverCreate` leaves no server when it fails: it returns 2 when the TCP port is taken, else 1.
- **Transports:** `src/cTransport.h` carries the server's stream: TCP, or WebSocket on a second port ([ADR ROBO-017](../../docs/decisions/ROBO-017-transport-seam-and-websocket.md)), whose clients the TLS proxy names ([ADR ROBO-426](../../docs/decisions/ROBO-426-the-proxy-names-browser-players.md)).
- **Internals:** `src/` (`cClient`, `cServer`, `cConnection`, `cPeer*`, `cPacket`, `md5c`). The master server also reads `src/cPacket.h` and `src/cConnection.h`.
- **Depends on:** `zeven_core`, pthreads; `ws2_32` and `iphlpapi` on Windows.
- **Used by:** `bv2`, `bv2dedicated`, `bv2master`.

## Gotchas

- Wire fields are 32-bit (`INT4`/`UINT4`, `platform.h`). The handshake and packet headers are fixed 4-byte fields.
- Connection handles are `babonetID`, not game `playerID`; `bb_serverSend` destination 0 is broadcast.
- `bb_peerReceive` returns untrusted UDP data: compare `dataSize` with the struct before reading. A packet without data has `dataSize` 0 and a pointer that must not be read.
- A peer holds at most 128 received packets, all peers together 1024, LAN packets aside ([ADR ROBO-449](../../docs/decisions/ROBO-449-udp-limits-over-all-peers.md)). A numbered packet past that is not confirmed, so its sender repeats it; an unsafe one is lost. A datagram adds no peer past 4096, or 32 from one address. The LAN port ignores numbered packets. `bb_peerSend(-1, ...)` drops a broadcast while one of its type still waits ([ADR ROBO-411](../../docs/decisions/ROBO-411-udp-peer-limits.md)).
- LAN-off mode: when the system refuses UDP port 11111 because another process on the host holds it and doesn't share it (babonet processes do, [ADR ROBO-396](../../docs/decisions/ROBO-396-processes-on-one-host-share-the-lan-port.md)), `cPeer2Peer` runs without LAN discovery: it drops broadcasts it should send and receives none. Unicast still works, so a server answers the browser's pings on its game port. Only `bb_peerGetLastError` reports it.
- Protocol analysis: [../../docs/analysis/ALGORITHM_01-Networking.md](https://github.com/Hub-Tansky/RoboViolence2/blob/fc0aff7c5aa946406c7c110e8e7c2d972a7daeb8/docs/analysis/ALGORITHM_01-Networking.md).
