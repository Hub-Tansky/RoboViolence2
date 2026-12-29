#!/usr/bin/env python3
"""Ping a game server as the server browser does (PNS-56): exit 0 when the port confirms, 1 with a message when not.

Usage: tools/babonet-ping.py <host> <port>
A babonet peer request (system interface, packet 1, TYPE_DEMAND carrying a 4-byte id) must come back as TYPE_CONFIRM
(game/src/CPing.cpp). Asks up to 10 times, 1 s apart. Python 3, stdlib only.
"""
import socket
import struct
import sys

HEADER = "<BIHH"  # interface, packet id, type, payload size (ExtractPacket in engine/babonet/src/cPeer2Peer.cpp)
HEADER_SIZE = struct.calcsize(HEADER)  # 9 bytes
INTERFACE_SYSTEM, TYPE_DEMAND, TYPE_CONFIRM = 0, 2, 3  # engine/babonet/src/cUDPpacket.h
FIRST_PACKET, REQUEST_ID = 1, struct.pack("<I", 7)


def confirms(data):
    n = 0
    while n + HEADER_SIZE <= len(data):
        interface, _, type_id, size = struct.unpack_from(HEADER, data, n)
        if interface == INTERFACE_SYSTEM and type_id == TYPE_CONFIRM and data[n + HEADER_SIZE:n + HEADER_SIZE + size] == REQUEST_ID:
            return True
        n += HEADER_SIZE + size
    return False


def main():
    if len(sys.argv) != 3 or not sys.argv[2].isdigit():
        sys.exit("usage: babonet-ping.py <host> <port>")
    host, port = sys.argv[1], int(sys.argv[2])
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(1)
    for _ in range(10):
        try:
            s.sendto(struct.pack(HEADER, INTERFACE_SYSTEM, FIRST_PACKET, TYPE_DEMAND, len(REQUEST_ID)) + REQUEST_ID, (host, port))
            if confirms(s.recv(1024)):
                print(f"{host}:{port} confirmed")
                return
        except socket.timeout:
            continue
        except (OSError, OverflowError) as e:
            sys.exit(f"{host}:{port}: {e}")
    sys.exit(f"{host}:{port}: no answer to 10 pings")


if __name__ == "__main__":
    main()
