"""Consistent hashing: servers and keys are hashed onto the same ring, and a key belongs to
the first server at or after it. When a server joins or leaves, only the keys next to it move."""

from algoviz import Tracer, fmath

RING = 64  # positions on the ring, numbered clockwise from the top
RADIUS = 0.8  # of the ring as it is drawn


def hash_of(name: str) -> int:
    """A 32-bit number computed from every letter of the name, then scrambled.

    Without the scrambling, names that differ in one letter would land side by side.
    """
    h = 0
    for letter in name:
        h = (h * 37 + ord(letter)) & 0xFFFFFFFF  # keep 32 bits: the same in every language
    h ^= h >> 16
    h = (h * 0x85EBCA6B) & 0xFFFFFFFF
    h ^= h >> 13
    h = (h * 0xC2B2AE35) & 0xFFFFFFFF
    h ^= h >> 16
    return h


def position_of(name: str) -> int:
    """Where a name falls on the ring."""
    return hash_of(name) % RING


class HashRing:
    """Servers on a ring, each at `replicas` points, and the keys each one holds.

    `points` holds the ring positions of the server points in increasing order, and
    `owner[i]` is the number of the server whose point is at `points[i]`.
    """

    def __init__(self, t: Tracer, names: list[str], replicas: int) -> None:
        self.t = t
        self.names = names  # every server that may ever join: its number is its place in this list
        self.replicas = replicas
        self.circle = t.plane("circle", {"x_min": -1, "x_max": 1, "y_min": -1, "y_max": 1})
        self.points = t.array("points", [0] * (replicas * len(names)))
        self.load = t.table("load", ["keys"], names)
        self.circle.path("ring", [self._at(position) for position in range(RING)], closed=True)
        self.points.extent(0, self.points.size())
        self.size = 0  # server points on the ring
        self.owner: list[int] = []
        self.dot: list[int] = []  # dot[i] is the mark on the circle for points[i]
        self.taken = [False] * RING  # ring positions that hold a server point
        self.joined = [False] * len(names)
        self.servers = 0
        self.keys: list[str] = []  # every key stored, in order of arrival
        self.key_position: list[int] = []
        self.key_dot: list[int] = []
        self.held: list[list[int]] = [[] for _ in names]  # held[s]: the keys server s holds, as numbers into `keys`

    def _at(self, position: int) -> tuple[float, float]:
        """The place on the circle of a ring position: 0 at the top, going clockwise."""
        angle = 2.0 * fmath.PI * position / RING
        return RADIUS * fmath.sin(angle), RADIUS * fmath.cos(angle)

    def _successor(self, position: int) -> int:
        """Binary search for the first server point at or after a position, wrapping round to the first of all."""
        lo = 0
        hi = self.size
        while lo < hi:
            mid = (lo + hi) // 2
            if self.points.get(mid) < position:
                lo = mid + 1
            else:
                hi = mid
        if lo == self.size:
            lo = 0  # past the last point: carry on round to the first
        self.points.pointer("found", lo)
        return lo

    def locate(self, key: str) -> int:
        """The number of the server a key belongs to. There must be a server on the ring."""
        position = position_of(key)
        self.t.set("hash", f"{key} -> {position}")
        return self.owner[self._successor(position)]

    def put(self, key: str) -> int:
        """Store a key on the server it belongs to, and return that server's number."""
        if key in self.keys:
            return self.locate(key)  # stored already: it is where a lookup finds it
        position = position_of(key)
        self.t.set("hash", f"{key} -> {position}")
        x, y = self._at(position)
        dot = self.circle.add(x, y, key)
        i = self._successor(position)
        server = self.owner[i]
        self.circle.pair(dot, self.dot[i])
        self.circle.group(dot, server)
        self.keys.append(key)
        self.key_position.append(position)
        self.key_dot.append(dot)
        self.held[server].append(len(self.keys) - 1)
        self.load.set(0, server, len(self.held[server]))
        return server

    def lookup(self, key: str) -> int:
        """Find the server a key belongs to, as a client would."""
        server = self.locate(key)
        self.t.note(f"{key} is at {position_of(key)}: the first server point at or after it belongs to {self.names[server]}")
        return server

    def join(self, server: int) -> int:
        """Put a server on the ring. Returns how many keys moved to it."""
        if self.joined[server]:
            return 0
        self.joined[server] = True
        self.servers += 1
        self.load.set(0, server, 0)
        moved = 0
        for replica in range(1, self.replicas + 1):
            point = f"{self.names[server]}_{replica}"
            position = position_of(point)
            while self.taken[position]:
                position = (position + 1) % RING  # that position has a server point already: take the next
            self.taken[position] = True
            self.t.set("hash", f"{point} -> {position}")
            i = self._insert(position, server)
            moved += self._take_over(i)
        return moved

    def _insert(self, position: int, server: int) -> int:
        """Add a server point, keeping the points in order. Returns where it went."""
        i = self.size
        while i > 0 and self.points.peek(i - 1) > position:
            self.points.set(i, self.points.peek(i - 1))  # shift the later points up to make room
            i -= 1
        self.points.set(i, position)
        self.size += 1
        x, y = self._at(position)
        dot = self.circle.add(x, y, self.names[server], "diamond")
        self.circle.group(dot, server)
        self.owner.insert(i, server)
        self.dot.insert(i, dot)
        return i

    def _take_over(self, i: int) -> int:
        """Move to the new point at `points[i]` the keys between the point before it and itself."""
        if self.size == 1:
            return 0
        server = self.owner[i]
        after = self.owner[(i + 1) % self.size]  # until now these keys went on to the next point
        if after == server:
            return 0
        before = self.points.peek((i + self.size - 1) % self.size)
        position = self.points.peek(i)
        moving = [k for k in self.held[after] if in_arc(self.key_position[k], before, position)]
        if not moving:
            return 0
        self.circle.path("arc", self._arc(before, position), state="active")
        listed = ", ".join(self.keys[k] for k in moving)
        self.t.note(f"{self.names[server]} takes the keys after {before} up to {position} from {self.names[after]}: {listed}")
        for k in moving:
            self.circle.group(self.key_dot[k], server)
            self.held[server].append(k)
        self.held[after] = [k for k in self.held[after] if k not in moving]
        self.load.set(0, after, len(self.held[after]))
        self.load.set(0, server, len(self.held[server]))
        self.circle.path("arc", [])
        return len(moving)

    def _arc(self, before: int, position: int) -> list[tuple[float, float]]:
        """The stretch of the ring from one position clockwise to another."""
        arc = [self._at(before)]
        while before != position:
            before = (before + 1) % RING
            arc.append(self._at(before))
        return arc

    def leave(self, server: int) -> int:
        """Take a server off the ring. Its keys go to whichever server now follows them. Returns how many."""
        if not self.joined[server] or self.servers == 1:
            return 0
        self.joined[server] = False
        self.servers -= 1
        i = 0
        while i < self.size:
            if self.owner[i] == server:
                self._remove(i)
            else:
                i += 1
        orphans = self.held[server]
        self.held[server] = []
        self.load.set(0, server, 0)
        if orphans:
            self.t.note(f"{self.names[server]} has left: each of its keys goes on round the ring to the next server point")
        for k in orphans:
            i = self._successor(self.key_position[k])
            heir = self.owner[i]
            self.circle.pair(self.key_dot[k], self.dot[i])
            self.circle.group(self.key_dot[k], heir)
            self.held[heir].append(k)
            self.load.set(0, heir, len(self.held[heir]))
        return len(orphans)

    def _remove(self, i: int) -> None:
        """Take the server point at `points[i]` off the ring and close the gap."""
        self.taken[self.points.peek(i)] = False
        self.circle.remove(self.dot[i])
        for j in range(i, self.size - 1):
            self.points.set(j, self.points.peek(j + 1))
        self.size -= 1
        self.points.extent(self.size, self.points.size())
        del self.owner[i]
        del self.dot[i]

    def moved_by_modulo(self, before: int, after: int) -> int:
        """How many of the keys would change server under `hash mod servers` when the number of servers changes."""
        return sum(1 for key in self.keys if hash_of(key) % before != hash_of(key) % after)

    def holdings(self) -> list[list[str]]:
        """The keys each server holds, in the order they came to it, untraced."""
        return [[self.keys[k] for k in held] for held in self.held]

    def ring_points(self) -> list[tuple[int, int]]:
        """Every server point as (position, server number), in ring order, untraced."""
        return [(self.points.peek(i), self.owner[i]) for i in range(self.size)]


def in_arc(position: int, before: int, upto: int) -> bool:
    """Whether a ring position lies after `before` and at or before `upto`, going clockwise."""
    if before < upto:
        return before < position <= upto
    return position > before or position <= upto  # the arc passes the top of the ring


def run(input: dict, t: Tracer) -> None:
    names = input["servers"]
    ring = HashRing(t, names, input["replicas"])
    for name, what in input["operations"]:
        if name == "join":
            servers = ring.servers
            moved = ring.join(names.index(what))
            if servers > 0 and ring.servers > servers and len(ring.keys) > 0:
                modulo = ring.moved_by_modulo(servers, servers + 1)
                t.note(
                    f"{moved} of {len(ring.keys)} keys moved to {what}. "
                    f"Under hash mod servers, going from {servers} to {servers + 1} would move {modulo} of them"
                )
        elif name == "leave":
            servers = ring.servers
            moved = ring.leave(names.index(what))
            if ring.servers < servers and len(ring.keys) > 0:
                modulo = ring.moved_by_modulo(servers, servers - 1)
                t.note(
                    f"{moved} of {len(ring.keys)} keys moved off {what}. "
                    f"Under hash mod servers, going from {servers} to {servers - 1} would move {modulo} of them"
                )
        elif name == "put" and ring.servers > 0:
            ring.put(what)
        elif name == "lookup" and ring.servers > 0:
            ring.lookup(what)
