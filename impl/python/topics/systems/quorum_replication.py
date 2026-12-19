"""Quorum replication: a key is kept on N replicas, a write is acknowledged once W of them have
stored it, and a read answers once R of them have replied. Versions are numbered by the one client
that writes, so the reader keeps the highest version it hears. When R + W > N every read quorum
shares a replica with every write quorum, so a read sees the latest acknowledged write. After
answering, the reader writes the newest copy back to any replica that replied with an older one (read
repair). While a replica is down, the next node on the ring takes its copy with a hint saying whose it
is, and hands it back when the replica returns (a sloppy quorum with hinted handoff)."""

from algoviz import TracedGraph, TracedGrid, Tracer

VERSION, VALUE, HINT = 0, 1, 2  # the columns of the replicas table


def owner_of(targets: list[tuple[int, int]], node: int) -> int:
    """The replica a target stands in for, or -1 if it is on the preference list itself."""
    for target, owner in targets:
        if target == node:
            return owner
    return -1


class Cluster:
    def __init__(self, g: TracedGraph, t: Tracer, n: int, r: int, w: int, initial: int) -> None:
        self.g = g
        self.t = t
        self.replicas = g.size() - 1  # nodes 0 .. replicas - 1 form the ring; the last node is the client
        self.client = self.replicas
        self.n, self.r, self.w = n, r, w
        self.version = [0] * self.replicas  # 0: the node holds no copy of the key
        self.value = [0] * self.replicas
        self.hint = [-1] * self.replicas  # the replica a stand-in holds its copy for, or -1
        self.down = [False] * self.replicas
        self.shown = ["idle"] * self.replicas  # the mark each node shows
        self.labelled: list[int] = []  # replicas whose link to the client carries a label
        self.writes = 0  # the client numbers its writes: version 1 is the initial value
        self.acknowledged = 0  # the version of the latest write that reached W replicas
        self.table = t.table("replicas", [g.label(i) for i in range(self.replicas)], ["version", "value", "hint for"])
        t.set("N", n)
        t.set("R", r)
        t.set("W", w)
        for i in range(n):  # the key's preference list: the first N nodes on the ring
            self.store(i, 1, initial)
        self.acknowledged = 1
        self.paint()

    def store(self, node: int, version: int, value: int) -> None:
        self.version[node] = version
        self.value[node] = value
        self.table.set(node, VERSION, version)
        self.table.set(node, VALUE, value)

    def put(self, node: int, owner: int, version: int, value: int) -> None:
        """Store a version on a node unless it has a newer one; a stand-in also records whose copy it is."""
        if version > self.version[node]:
            self.store(node, version, value)
        if owner >= 0 and self.hint[node] != owner:
            self.hint[node] = owner
            self.table.set_text(node, HINT, self.g.label(owner))

    def paint(self) -> None:
        """Mark every node: down, holding a hinted copy, up to date, stale, or holding nothing."""
        newest = max(self.version)
        for i in range(self.replicas):
            if self.down[i]:
                state = "pivot"
            elif self.hint[i] >= 0:
                state = "frontier"
            elif self.version[i] == 0:
                state = "idle"
            elif self.version[i] == newest:
                state = "done"
            else:
                state = "rejected"
            if state != self.shown[i]:
                self.g.mark_node(i, state)
                self.shown[i] = state

    def send(self, node: int, text: str) -> None:
        self.g.label_edge(self.client, node, text)
        if node not in self.labelled:
            self.labelled.append(node)

    def clear_links(self) -> None:
        for node in self.labelled:
            self.g.label_edge(self.client, node, None)
        self.labelled = []

    def targets(self) -> list[tuple[int, int]]:
        """The first N nodes that are up, walking the ring from the key's home. A node beyond the
        preference list stands in for the first replica of the list that is down: (node, for whom)."""
        missing = [i for i in range(self.n) if self.down[i]]
        chosen = []
        for i in range(self.replicas):
            if len(chosen) == self.n:
                break
            if self.down[i]:
                continue
            if i < self.n:
                chosen.append((i, -1))
            else:
                chosen.append((i, missing.pop(0)))
        return chosen

    def write(self, value: int, replies: list[int]) -> bool:
        """Send the new version to every target; the ones in `replies` store it and acknowledge, in
        that order. Return whether W acknowledgements came back."""
        self.clear_links()
        self.writes += 1
        version = self.writes + 1
        self.t.set("operation", f"write {value} as version {version}")
        targets = self.targets()
        for node, owner in targets:
            self.send(node, f"put #{version}")
            if owner >= 0:
                self.t.note(f"{self.g.label(owner)} is down: {self.g.label(node)} takes its copy, with a hint "
                            f"that it belongs to {self.g.label(owner)}")
        acks = 0
        for node in replies:
            owner = owner_of(targets, node)
            self.g.inspect(self.client, node)
            self.put(node, owner, version, value)
            self.send(node, "ack")
            acks += 1
            if acks == self.w:
                self.acknowledged = version
                self.t.set("acknowledged", version)
                self.t.note(f"W = {self.w} acknowledged: the client is told the write succeeded")
        self.paint()
        lost = [self.g.label(node) for node, _ in targets if node not in replies]
        if lost:
            if len(lost) == 1:
                self.t.note(f"The put to {lost[0]} is lost: it keeps the older version")
            else:
                self.t.note(f"The puts to {', '.join(lost)} are lost: they keep the older version")
        if acks == 0:
            self.t.note(f"No acknowledgements of W = {self.w}: the write failed")
        elif acks < self.w:
            kept = ", ".join(self.g.label(node) for node in replies)
            self.t.note(f"Only {acks} of W = {self.w} acknowledged: the client is told the write failed, yet "
                        f"version {version} stays on {kept} and nothing removes it")
        return acks >= self.w

    def read(self, replies: list[int]) -> int:
        """Ask every target; answer with the newest of the first R replies, then repair every replica
        that replied with an older version. Return the value read, or -1 if fewer than R replied."""
        self.clear_links()
        self.t.set("operation", "read")
        targets = self.targets()
        for node, _ in targets:
            self.send(node, "get")
        answer = -1
        best = -1
        for k, node in enumerate(replies):
            self.g.inspect(node, self.client)
            version = self.table.get(node, VERSION)
            value = self.table.get(node, VALUE)
            self.send(node, f"#{version} = {value}" if version > 0 else "no copy")
            if k < self.r and version > best:
                best = version
                answer = value
            if k == self.r - 1:
                self.t.set("read", answer)
                if best < self.acknowledged:
                    self.t.note(f"Replies from R = {self.r}: the newest is version {best}, so the read returns "
                                f"{answer}, a stale value, though version {self.acknowledged} was acknowledged")
                else:
                    self.t.note(f"Replies from R = {self.r}: the newest is version {best}, so the read returns {answer}")
        if len(replies) < self.r:
            self.t.note(f"Only {len(replies)} of R = {self.r} replied: the read fails")
            return -1
        newest = max(self.version[node] for node in replies)
        source = next(node for node in replies if self.version[node] == newest)
        for node in replies:
            if self.version[node] < newest:
                owner = owner_of(targets, node)
                self.put(node, owner, newest, self.value[source])
                self.send(node, f"repair #{newest}")
                self.t.note(f"Read repair: {self.g.label(node)} answered with an older version, so it is sent "
                            f"version {newest}")
        self.paint()
        return answer

    def fail(self, node: int) -> None:
        self.clear_links()
        self.down[node] = True
        self.t.set("operation", f"{self.g.label(node)} goes down")
        self.paint()

    def recover(self, node: int) -> None:
        """The node comes back; every stand-in holding a copy for it hands the copy over and drops it."""
        self.clear_links()
        self.down[node] = False
        self.t.set("operation", f"{self.g.label(node)} comes back")
        for holder in range(self.replicas):
            if self.hint[holder] != node:
                continue
            linked = any((u == holder and v == node) or (u == node and v == holder) for u, v, _ in self.g.edges())
            if not linked:
                self.g.add_edge(holder, node)
            self.g.label_edge(holder, node, f"handoff #{self.version[holder]}")
            if self.version[holder] > self.version[node]:
                self.store(node, self.version[holder], self.value[holder])
            self.t.note(f"Hinted handoff: {self.g.label(holder)} gives {self.g.label(node)} the copy it kept for it, "
                        "then deletes its own")
            self.hint[holder] = -1
            self.version[holder] = 0
            self.value[holder] = 0
            self.table.clear(holder, VERSION)
            self.table.clear(holder, VALUE)
            self.table.clear(holder, HINT)
            if linked:
                self.g.label_edge(holder, node, None)
            else:
                self.g.remove_edge(holder, node)
        self.paint()


def replicate(g: TracedGraph, t: Tracer, n: int, r: int, w: int, initial: int, ops: list[dict]) -> Cluster:
    """Apply the operations in order and return the cluster. Replies name nodes by number."""
    cluster = Cluster(g, t, n, r, w, initial)
    for op in ops:
        if op["op"] == "write":
            cluster.write(op["value"], op["replies"])
        elif op["op"] == "read":
            cluster.read(op["replies"])
        elif op["op"] == "down":
            cluster.fail(op["node"])
        else:
            cluster.recover(op["node"])
    return cluster


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Up to date")
    t.legend("rejected", "Stale")
    t.legend("frontier", "Holds a hint")
    t.legend("pivot", "Down")
    g = t.graph("ring", input["graph"])
    labels = [g.label(i) for i in range(g.size())]
    ops = []
    for op in input["ops"]:
        if op["op"] in ("write", "read"):
            replies = [labels.index(name) for name in op["replies"]]
            ops.append({"op": op["op"], "value": op.get("value", 0), "replies": replies})
        else:
            ops.append({"op": op["op"], "node": labels.index(op["node"])})
    replicate(g, t, input["n"], input["r"], input["w"], input["initial"], ops)
