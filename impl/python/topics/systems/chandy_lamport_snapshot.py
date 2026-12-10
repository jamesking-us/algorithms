"""Chandy-Lamport snapshot: record a consistent global state of processes that keep passing messages
over FIFO channels, without stopping them. The initiator records its own state and sends a marker on
every outgoing channel. A process that receives its first marker records its state, sends markers on
all its outgoing channels, and starts recording what arrives on its other incoming channels; each
channel's recording stops when the marker comes down it. What a channel recorded is what was in
flight across the cut."""

from algoviz import TracedGraph, Tracer

MARKER = -1  # a message is a number of tokens, or the marker
RECORDED = 0  # the column of the snapshot table


class Snapshot:
    def __init__(self, g: TracedGraph, t: Tracer, tokens: list[int]) -> None:
        self.g = g
        self.t = t
        self.n = g.size()
        self.tokens = list(tokens)
        self.channels = [(u, v) for u, v, _ in g.edges()]  # channel c runs from process u to process v
        self.queue: list[list[int]] = [[] for _ in self.channels]  # oldest message first
        self.state_recorded = [False] * self.n
        self.recording = [False] * len(self.channels)
        self.snapshot = t.table("snapshot", [g.label(p) for p in range(self.n)] +
                                [f"{g.label(u)} to {g.label(v)}" for u, v in self.channels], ["recorded"])
        for p in range(self.n):
            g.set_value(p, self.tokens[p])
        t.set("tokens", sum(self.tokens))

    def channel(self, u: int, v: int) -> int:
        return self.channels.index((u, v))

    def show(self, c: int) -> None:
        """Label a channel with what is in it, the next message to arrive first; M is a marker."""
        u, v = self.channels[c]
        if self.queue[c]:
            self.g.label_edge(u, v, " ".join("M" if m == MARKER else str(m) for m in self.queue[c]))
        else:
            self.g.label_edge(u, v, None)

    def send(self, u: int, v: int, message: int) -> None:
        c = self.channel(u, v)
        self.queue[c].append(message)
        self.show(c)

    def transfer(self, p: int, q: int, amount: int) -> None:
        """Process p sends some of its tokens to q."""
        self.tokens[p] -= amount
        self.g.set_value(p, self.tokens[p])
        self.send(p, q, amount)

    def record_state(self, p: int, via: int) -> None:
        """Process p records its own state, sends a marker on every outgoing channel and starts recording
        every incoming channel except `via`, the one its first marker came down (-1 for the initiator)."""
        self.state_recorded[p] = True
        self.snapshot.set(p, RECORDED, self.tokens[p])
        self.g.mark_node(p, "done")
        for c, (u, v) in enumerate(self.channels):
            if u == p:
                self.send(p, v, MARKER)
        for c, (u, v) in enumerate(self.channels):
            if v == p and c != via:
                self.recording[c] = True
                self.snapshot.set(self.n + c, RECORDED, 0)
                self.g.mark_edge(u, v, "frontier")

    def receive(self, c: int) -> None:
        """The oldest message on channel c arrives."""
        u, v = self.channels[c]
        message = self.queue[c].pop(0)
        self.g.inspect(u, v)
        self.show(c)
        if message == MARKER:
            if not self.state_recorded[v]:
                self.t.note(f"{self.g.label(v)} gets its first marker, from {self.g.label(u)}: it records its "
                            f"{self.tokens[v]} tokens, and the channel from {self.g.label(u)} as empty")
                self.snapshot.set(self.n + c, RECORDED, 0)
                self.finish_channel(c)
                self.record_state(v, c)
            else:
                self.recording[c] = False
                self.finish_channel(c)
            return
        self.tokens[v] += message
        self.g.set_value(v, self.tokens[v])
        if self.recording[c]:  # sent before u recorded its state, received after v recorded its own
            recorded = self.snapshot.get(self.n + c, RECORDED)
            self.snapshot.set(self.n + c, RECORDED, recorded + message)
            self.t.note(f"This message of {message} was in flight across the cut: it goes into the record of the "
                        f"channel from {self.g.label(u)} to {self.g.label(v)}")

    def finish_channel(self, c: int) -> None:
        u, v = self.channels[c]
        self.g.mark_edge(u, v, "done")
        self.snapshot.mark(self.n + c, RECORDED, "done")

    def drain(self) -> None:
        """Deliver everything still in the channels, a message from each in turn, so every marker arrives."""
        while any(self.queue):
            for c in range(len(self.channels)):
                if self.queue[c]:
                    self.receive(c)


def chandy_lamport(g: TracedGraph, t: Tracer, tokens: list[int], events: list[list]) -> Snapshot:
    """Play the events, then drain the channels, and return the snapshot. An event is ["send", p, q, k]
    (p sends k tokens to q), ["receive", p, q] (the oldest message from p to q arrives) or ["snapshot", p]
    (p starts a snapshot)."""
    s = Snapshot(g, t, tokens)
    for event in events:
        if event[0] == "send":
            s.transfer(event[1], event[2], event[3])
        elif event[0] == "receive":
            s.receive(s.channel(event[1], event[2]))
        elif not s.state_recorded[event[1]]:
            t.note(f"{g.label(event[1])} starts a snapshot: it records its {s.tokens[event[1]]} tokens and sends "
                   "a marker on each of its outgoing channels")
            s.record_state(event[1], -1)
    s.drain()
    total = 0
    for row in range(s.snapshot.rows()):
        total += s.snapshot.get(row, RECORDED)
    t.set("tokens in snapshot", total)
    t.note(f"The snapshot holds {total} tokens, as many as the system has always had: no token is counted "
           "twice and none is missed")
    return s


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Recording")
    t.legend("done", "Recorded")
    g = t.graph("processes", input["graph"])
    chandy_lamport(g, t, input["tokens"], input["events"])
