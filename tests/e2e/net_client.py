"""A second Robo Violence 2 client, written from docs/protocol.md: joins, walks, shoots and reads state without graphics
(ROBO-372). Every message's layout comes from the table in that document."""
import hashlib
import hmac
import math
import os
import re
import select
import socket
import struct
import threading
import time

DOC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "docs", "protocol.md")
VERSION = 22100
FORMATS = {"bool": "?", "char": "b", "int8": "b", "uint8": "B", "int16": "h", "uint16": "H", "int32": "i", "uint32": "I", "float": "f"}
SMG, KNIVES = 0, 10  # game/src/GameVar.h
TICK, SPEED = 0.1, 3.0  # seconds between position messages; map units per second, under the server's limit

with open(DOC, encoding="utf-8") as doc:
    # {message: (id, [(type, count or 0, field)])}
    MESSAGES = {name: (int(i), [(t, int(n or 0), f) for t, n, f in re.findall(r"`(\w+)(?:\[(\d+)\])? (\w+)`", cells)])
                for i, name, cells in re.findall(r"^\| (\d+) \| `(NET_\w+)` \|[^|]*\|[^|]*\| (.*) \|$", doc.read(), re.M)}
NAMES = {i: name for name, (i, _) in MESSAGES.items()}


def is_text(ctype, count):
    return ctype == "char" and count > 3  # char[3] is a velocity or a normal


def pack(name, values):
    out = b""
    for ctype, count, field in MESSAGES[name][1]:
        if is_text(ctype, count):
            out += struct.pack(f"<{count}s", values.get(field, "").encode())
        else:
            value = values.get(field, [0] * count if count else 0)
            out += struct.pack(f"<{count or 1}{FORMATS[ctype]}", *(value if count else [value]))
    return out


def unpack(name, data):
    out, at = {}, 0
    for ctype, count, field in MESSAGES[name][1]:
        text = is_text(ctype, count)
        fmt = f"<{count}s" if text else f"<{count or 1}{FORMATS[ctype]}"
        value = struct.unpack_from(fmt, data, at)
        out[field] = value[0].split(b"\0")[0].decode(errors="replace") if text else value if count else value[0]
        at += struct.calcsize(fmt)
    return out


def batch_key(number):
    digest = hashlib.md5(str(number).encode()).hexdigest()
    return (digest[1] + digest[3] + digest[5] + digest[7]).encode()


class NetClient:
    """Joins as a spectator and stays connected on its own thread until close() or until the server drops it"""

    def __init__(self, name):
        self.name = name
        self.slot = self.id = self.nonce = self.position = None  # position: [x, y, z] while alive
        self.joined = self.closed = False
        self.team, self.flags, self.shots = -1, [-2, -2], 0  # shots: ours, as the server reported them
        self.seen = {}  # {slot: positions of the other players, as the server passed them on}
        self.target = [0, 0]
        self.lock = threading.Lock()
        self.start = time.time()
        self.sock = socket.create_connection(("127.0.0.1", 3333), timeout=10)
        counter, = struct.unpack("<33xI", self.read(37))
        self.sent = self.received = counter
        self.thread = threading.Thread(target=self.run, daemon=True)
        self.thread.start()

    def read(self, size):
        data = b""
        while len(data) < size:
            part = self.sock.recv(size - len(data))
            if not part:
                raise ConnectionError("connection closed")
            data += part
        return data

    def send(self, name, **values):
        payload = pack(name, values)
        with self.lock:
            self.sent += 1
            self.sock.sendall(b"RND1" + batch_key(self.sent) + b"\1" + struct.pack("<HH", len(payload), MESSAGES[name][0]) + payload)

    def run(self):
        next_tick = time.time()
        try:
            while True:
                if select.select([self.sock], [], [], max(0, next_tick - time.time()))[0]:
                    self.batch()
                if time.time() >= next_tick:
                    next_tick += TICK
                    self.tick()
        except OSError as error:  # dropped by the server, or close()
            print(f"{self.name}: {error}")
            self.closed = True

    def batch(self):
        head = self.read(9)
        self.received += 1
        if head[:4] != b"RND1" or head[4:8].lower() != batch_key(self.received):
            raise ConnectionError("bad batch key")
        for _ in range(head[8]):
            size, mid = struct.unpack("<HH", self.read(4))
            data = self.read(size)
            self.handle(NAMES[mid], unpack(NAMES[mid], data))

    def handle(self, name, m):
        mine = m.get("playerID") == self.slot
        if name == "NET_SVCL_NEWPLAYER" and self.slot is None:  # the first one is ours
            self.slot, self.id = m["newPlayerID"], m["baboNetID"]
        elif name == "NET_SVCL_JOIN_CHALLENGE":
            self.nonce = bytes(m["nonce"])
        elif name == "NET_SVCL_GAMEVERSION":
            if m["gameVersion"] != VERSION:
                raise ConnectionError(f"server version {m['gameVersion']}, not {VERSION}")
            proof = hmac.new(b"", b"join\0" + self.nonce, hashlib.sha256).digest()
            self.send("NET_CLSV_GAMEVERSION_ACCEPTED", proof=proof)
            self.send("NET_CLSV_SVCL_PLAYER_INFO", playerName=self.name)
        elif name == "NET_SVCL_SERVER_INFO":
            self.joined = True
        elif name == "NET_SVCL_PING":
            self.send("NET_CLSV_PONG")
        elif name == "NET_CLSV_SVCL_TEAM_REQUEST" and mine:
            self.team = m["teamRequested"]
        elif name == "NET_SVCL_PLAYER_SPAWN" and mine:
            position = [v / 10 for v in m["position"]]
            self.target = position[:2]
            self.position = position  # last: the test sets its own target once it sees this
        elif name == "NET_SVCL_PLAYER_HIT" and mine and m["damage"] <= 0:  # damage is the life left
            self.position = None
        elif name == "NET_CLSV_SVCL_PLAYER_COORD_FRAME" and not mine:
            self.seen.setdefault(m["playerID"], set()).add(tuple(m["position"][:2]))
        elif name == "NET_SVCL_PLAYER_SHOOT" and mine:
            self.shots += 1
        elif name == "NET_SVCL_CHANGE_FLAG_STATE":
            self.flags[m["flagID"]] = m["newFlagState"]
        elif name == "NET_SVCL_FLAG_ENUM":
            self.flags = list(m["flagState"])

    def tick(self):
        """Walks towards the target in a straight line and reports the position"""
        if not self.position:
            return
        to = [t - p for t, p in zip(self.target, self.position)]
        distance = math.hypot(*to)
        speed = min(SPEED, distance / TICK)
        vel = [speed * d / distance if distance else 0 for d in to]
        for k in range(2):
            self.position[k] += vel[k] * TICK
        self.send("NET_CLSV_SVCL_PLAYER_COORD_FRAME", babonetID=self.id, frameID=int((time.time() - self.start) * 30), camPosZ=7,
                  position=[round(p * 100) for p in self.position], vel=[round(v * 10) for v in vel] + [0],
                  mousePos=[round(t * 100) for t in self.target] + [0])

    def join_team(self, team):
        self.send("NET_CLSV_SVCL_TEAM_REQUEST", teamRequested=team)

    def spawn(self):
        self.send("NET_CLSV_SPAWN_REQUEST", weaponID=SMG, meleeID=KNIVES, skin="ball25")

    def shoot(self, dx, dy):
        """Fires along the unit direction (dx, dy)"""
        position = self.position  # a hit on the reading thread can clear it
        if position:
            self.send("NET_CLSV_PLAYER_SHOOT", weaponID=SMG, p1=[round(p * 100) for p in position], p2=[round(dx * 100), round(dy * 100), 0])

    def close(self):
        self.sock.shutdown(socket.SHUT_RDWR)
        self.thread.join(5)
        self.sock.close()
