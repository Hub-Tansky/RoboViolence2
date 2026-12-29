# ROBO-396: babonet processes on one host share the LAN port

- Status: Accepted (since ROBO-461 `babonet_lan_port_shared` checks macOS only on a Mac that delivers broadcasts; the `macos` workflow skips it where the hosted Mac delivers none)
- Date: 2026-12-28
- Affects: `engine/babonet/src/cPeer2Peer.cpp`; ROBO-396

## Context
- LAN discovery is a UDP broadcast to port 11111, which every babonet process binds. With a server and a client on one Mac, the second one got no port and no LAN discovery.
- The socket already sets `SO_REUSEADDR` (`engine/babonet/src/cPeer2Peer.cpp:100`). What two processes need to bind one UDP port and all receive a broadcast differs:

| System | Needs | Checked by |
|---|---|---|
| Linux | `SO_REUSEADDR` in both | `babonet_lan_port_shared` |
| macOS | `SO_REUSEPORT` in both | `babonet_lan_port_shared` in the `macos` workflow |
| Windows | `SO_REUSEADDR` in both | `babonet_lan_port_shared` |

## Decision
- On macOS the LAN socket also sets `SO_REUSEPORT`. Linux and Windows stay as they were.
- The game port's socket doesn't: two servers must not share a port, and pings go there.

## Consequences
- A local server and client both get LAN discovery. A process of an older release on the same Mac doesn't set the option, so it still keeps the port to itself.
- A process that can't share the port runs with LAN discovery off, as before.
- Rejected: `SO_REUSEPORT` on Linux. It isn't needed there, and it spreads unicast datagrams over the sockets.
