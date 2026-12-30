#!/usr/bin/env python3
"""roboviolence-server keeps running when UDP packets on its game port don't hold what their type needs (ROBO-407, ROBO-410).

Usage: test_server_udp.py <roboviolence-server> <scratch pref dir>
Each of these packets comes from its own socket, so the server sees a new peer each time; they stay open to the end, so
no port is used twice. Then its memory must not grow with floods of LAN packets (ROBO-411). A server-browser ping
(game/src/CPing.cpp) before and after them has to be confirmed, and `quit` has to end the server with exit code 0.
"""
import os
import socket
import struct
import subprocess
import sys
import threading
import time

PORT = 3333  # content/main/LaunchScript/CTF.cfg
SYSTEM, USER = 0, 1  # INTERFACE_* in engine/babonet/src/cUDPpacket.h
ACK, PEER, DEMAND, CONFIRM = 0, 1, 2, 3  # TYPE_*, same file
LAN_QUERY, LAN_GAME = 301, 302  # NET_BROADCAST_* in game/src/netPacket.h

sockets = []


def packet(interface, packet_id, kind, data=b"", size=None):
    return struct.pack("<BIHH", interface, packet_id, kind, len(data) if size is None else size) + data


def new_socket():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(0.5)
    sockets.append(s)
    return s


def send(datagram):
    new_socket().sendto(datagram, ("127.0.0.1", PORT))


def ping():
    """True when the server confirms a ping within 10 s."""
    s = new_socket()
    for _ in range(20):
        try:
            s.sendto(packet(SYSTEM, 1, DEMAND, b"\x07\0\0\0") + packet(USER, 2, 0), ("127.0.0.1", PORT))
            answer = s.recv(2048)
        except OSError:  # no answer yet; Windows also reports a closed port here
            time.sleep(0.1)
            continue
        if packet(SYSTEM, 1, CONFIRM, b"\x07\0\0\0") in answer:
            return True
    return False


def memory(pid):
    """Resident memory in bytes; None where there is no /proc, or in a sanitizer run, which keeps freed memory."""
    if "ASAN_OPTIONS" in os.environ:
        return None
    try:
        with open(f"/proc/{pid}/statm") as f:
            return int(f.read().split()[1]) * os.sysconf("SC_PAGE_SIZE")
    except OSError:
        return None


def flood_grows_memory(pid, datagram, warmup, count):
    """Sends warmup, then count datagrams from four peers; an error text when memory grows by over 1 MB after the warmup."""
    peers = [new_socket() for _ in range(4)]
    for s in peers:
        s.sendto(packet(USER, 1, 7), ("127.0.0.1", PORT))
    before = None
    for i in range(warmup + count):
        if i == warmup:
            before = memory(pid)
        peers[i % 4].sendto(datagram, ("127.0.0.1", PORT))
        if i % 20 == 19:
            time.sleep(1 / 60)  # the server reads up to 29 datagrams per update
    if not ping():
        return "no answer to a ping after a flood"
    after = memory(pid)
    if before and after - before > 1024 * 1024:
        return f"memory grew by {(after - before) // 1024} KB"
    return None


def main():
    exe, pref = sys.argv[1], sys.argv[2]
    os.makedirs(pref, exist_ok=True)
    env = dict(os.environ, BV2_PREF_DIR=pref, BV2_MASTER_SERVERS="none")
    server = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env,
                              cwd=os.path.dirname(os.path.abspath(exe)))
    output = []
    reader = threading.Thread(target=lambda: output.append(server.stdout.read()))
    reader.start()
    failure = None
    try:
        server.stdin.write(b"execute CTF\n")
        server.stdin.flush()
        if not ping():
            failure = "no answer to a ping before the packets"
        else:
            for kind, wire_size in ((LAN_QUERY, 12), (LAN_GAME, 148)):
                for size in (0, 3, wire_size - 1, wire_size):
                    send(packet(USER, 1, kind, b"3" * size))  # at the full size: a key without its end
                    time.sleep(0.1)
            send(packet(USER, 1, 7, b"abc", size=60000))
            send(packet(SYSTEM, 1, DEMAND))
            send(packet(SYSTEM, 1, CONFIRM))
            send(packet(SYSTEM, 1, PEER))
            send(packet(SYSTEM, 1, ACK, b"abc"))
            send(b"".join(packet(USER, i, 7) for i in range(1, 111)))
            time.sleep(1)
            if server.poll() is not None:
                failure = "the server stopped"
            elif not ping():
                failure = "no answer to a ping after the packets"
            else:
                key = b"3333113333"
                game = packet(USER, 0, LAN_GAME, key.ljust(148, b"\0")) * 6
                query = packet(USER, 0, LAN_QUERY, key.ljust(12, b"\0")) * 48
                failure = flood_grows_memory(server.pid, game, 1000, 5000) or flood_grows_memory(server.pid, query, 7000, 3000)
        if server.poll() is None:
            server.stdin.write(b"quit\n")
            server.stdin.flush()
        server.wait(30)
    except (OSError, subprocess.TimeoutExpired) as error:
        failure = failure or f"the server did not quit: {error}"
    finally:
        if server.poll() is None:
            server.kill()
            server.wait()
        reader.join()
        for s in sockets:
            s.close()
    if not failure and server.returncode != 0:
        failure = f"exit code {server.returncode}"
    if failure:
        print(output[0].decode(errors="replace")[-4000:])
        print("FAIL:", failure)
        return 1
    print("ok: the server answers pings after UDP packets it can't use")
    return 0


if __name__ == "__main__":
    sys.exit(main())
