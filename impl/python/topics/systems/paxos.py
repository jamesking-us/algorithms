"""Paxos, single decree: proposers get a majority of acceptors to agree on one value, even when
proposals compete and messages are slow. In phase 1 a proposer picks a proposal number and asks the
acceptors to promise to ignore anything numbered lower; each promise reports the proposal the acceptor
last accepted. With promises from a majority, in phase 2 the proposer asks them to accept its number
with a value: the value of the highest-numbered proposal reported, or its own if none was. A value
accepted by a majority is chosen, and every later proposal carries it."""

from algoviz import TracedGraph, Tracer

IDLE, PREPARING, ACCEPTING, BACKING_OFF, LEARNED = 0, 1, 2, 3, 4  # what a proposer is doing
PREPARE, PROMISE, ACCEPT, ACCEPTED, REJECT = 0, 1, 2, 3, 4  # kinds of message
NUMBER, PROMISES, ACCEPTS, VALUE = 0, 1, 2, 3  # the columns of the proposers table
PROMISED, ACCEPTED_NUMBER, ACCEPTED_VALUE = 0, 1, 2  # the columns of the acceptors table


class Message:
    def __init__(self, kind: int, proposer: int, acceptor: int, number: int, value: int, other: int,
                 arrives: int) -> None:
        self.kind = kind
        self.proposer = proposer
        self.acceptor = acceptor
        self.number = number  # the proposal it is about
        self.value = value  # the value to accept, or in a promise the value already accepted
        self.other = other  # in a promise, the number already accepted; in a rejection, the number promised
        self.arrives = arrives

    def text(self) -> str:
        if self.kind == PREPARE:
            return f"prepare {self.number}"
        if self.kind == PROMISE:
            return f"promise {self.number}" + (f" [{self.other}: {self.value}]" if self.other > 0 else "")
        if self.kind == ACCEPT:
            return f"accept {self.number}: {self.value}"
        if self.kind == ACCEPTED:
            return f"accepted {self.number}"
        return f"reject {self.number} < {self.other}"


class Paxos:
    def __init__(self, g: TracedGraph, t: Tracer, values: list[int], delays: list[list[int]], retry: list[int],
                 down: list[int]) -> None:
        self.g = g
        self.t = t
        self.proposers = len(values)  # nodes 0 .. proposers - 1 propose; the rest accept
        self.acceptors = g.size() - self.proposers
        self.majority = self.acceptors // 2 + 1
        self.own = values  # the value each proposer would like chosen
        self.delays = delays  # delays[p][a]: ticks a message takes between proposer p and acceptor a
        self.retry = retry  # ticks a rejected proposer waits before it tries a higher number
        self.down = down  # acceptors that have crashed: messages to them are lost
        self.now = 0
        self.phase = [IDLE] * self.proposers
        self.number = [0] * self.proposers
        self.highest_seen = [0] * self.proposers  # the highest number it has heard of
        self.best = [0] * self.proposers  # the highest accepted number reported in promises this round
        self.retry_at = [-1] * self.proposers
        self.in_flight: list[Message] = []  # in the order they were sent
        self.chosen = 0  # the chosen value once a proposer has learned it; values are positive
        self.ptable = t.table("proposers", [g.label(p) for p in range(self.proposers)],
                              ["number", "promises", "accepts", "value"])
        # What each acceptor has promised and accepted; an empty cell reads as 0, nothing yet.
        self.atable = t.table("acceptors", [g.label(self.proposers + a) for a in range(self.acceptors)],
                              ["promised", "accepted", "value"])
        for a in down:
            g.mark_node(self.proposers + a, "pivot")

    def send(self, kind: int, p: int, a: int, number: int, value: int, other: int) -> None:
        m = Message(kind, p, a, number, value, other, self.now + self.delays[p][a])
        self.in_flight.append(m)
        self.g.label_edge(p, self.proposers + a, m.text())

    def show_link(self, p: int, a: int) -> None:
        """Label the link between p and a with the oldest message still on it, if any."""
        for m in self.in_flight:
            if m.proposer == p and m.acceptor == a:
                self.g.label_edge(p, self.proposers + a, m.text())
                return
        self.g.label_edge(p, self.proposers + a, None)

    def prepare(self, p: int) -> None:
        """Phase 1: take a number higher than any seen, and ask every acceptor for a promise."""
        n = p + 1
        while n <= self.highest_seen[p]:
            n += self.proposers  # proposer p owns the numbers p + 1, p + 1 + proposers, ...
        self.number[p] = n
        self.highest_seen[p] = n
        self.phase[p] = PREPARING
        self.best[p] = 0
        self.ptable.set(p, NUMBER, n)
        self.ptable.set(p, PROMISES, 0)
        self.ptable.clear(p, ACCEPTS)
        self.ptable.clear(p, VALUE)
        self.g.mark_node(p, "frontier")
        self.t.note(f"{self.g.label(p)} starts proposal {n}: it asks the acceptors to promise to ignore any "
                    f"proposal numbered below {n}")
        for a in range(self.acceptors):
            self.send(PREPARE, p, a, n, 0, 0)

    def on_prepare(self, m: Message) -> None:
        a = m.acceptor
        promised = self.atable.get(a, PROMISED)
        if m.number > promised:
            self.atable.set(a, PROMISED, m.number)
            accepted = self.atable.get(a, ACCEPTED_NUMBER)
            value = self.atable.get(a, ACCEPTED_VALUE)
            if accepted == 0:
                self.g.mark_node(self.proposers + a, "visited")
            self.send(PROMISE, m.proposer, a, m.number, value, accepted)
        else:
            self.send(REJECT, m.proposer, a, m.number, 0, promised)

    def on_promise(self, m: Message) -> None:
        p = m.proposer
        if self.phase[p] != PREPARING or m.number != self.number[p]:
            return  # a late reply to a round it has left
        promises = self.ptable.get(p, PROMISES) + 1
        self.ptable.set(p, PROMISES, promises)
        if m.other > self.best[p]:  # the acceptor had accepted something: remember the highest such
            self.best[p] = m.other
            self.ptable.set(p, VALUE, m.value)
        if promises < self.majority:
            return
        # Phase 2: propose the value of the highest-numbered proposal reported, or our own.
        name = self.g.label(p)
        if self.best[p] == 0:
            self.ptable.set(p, VALUE, self.own[p])
            self.t.note(f"{name} has promises from a majority, and none of them has accepted anything: it may "
                        f"propose its own value, {self.own[p]}")
        else:
            value = self.ptable.value(p, VALUE)
            self.t.note(f"{name} has promises from a majority. The highest proposal they report as accepted "
                        f"is {self.best[p]} with value {value}, so {name} must propose {value}, not a value "
                        f"of its own")
        value = self.ptable.get(p, VALUE)
        self.phase[p] = ACCEPTING
        self.ptable.set(p, ACCEPTS, 0)
        self.g.mark_node(p, "active")
        for a in range(self.acceptors):
            self.send(ACCEPT, p, a, self.number[p], value, 0)

    def on_accept(self, m: Message) -> None:
        a = m.acceptor
        promised = self.atable.get(a, PROMISED)
        if m.number >= promised:
            self.atable.set(a, PROMISED, m.number)
            self.atable.set(a, ACCEPTED_NUMBER, m.number)
            self.atable.set(a, ACCEPTED_VALUE, m.value)
            self.g.mark_node(self.proposers + a, "path")
            self.send(ACCEPTED, m.proposer, a, m.number, m.value, 0)
        else:
            self.send(REJECT, m.proposer, a, m.number, 0, promised)

    def on_accepted(self, m: Message) -> None:
        p = m.proposer
        if self.phase[p] != ACCEPTING or m.number != self.number[p]:
            return
        accepts = self.ptable.get(p, ACCEPTS) + 1
        self.ptable.set(p, ACCEPTS, accepts)
        if accepts == self.majority:
            self.phase[p] = LEARNED
            self.g.mark_node(p, "done")
            if self.chosen == 0:
                self.chosen = m.value
                self.t.set("chosen", m.value)
                self.t.note(f"A majority has accepted proposal {m.number}: the value {m.value} is chosen, and every "
                            "later proposal will carry it")
            else:
                self.t.note(f"A majority has accepted proposal {m.number} too, with the same value {m.value}: "
                            f"{self.g.label(p)} learns it")

    def on_reject(self, m: Message) -> None:
        p = m.proposer
        self.highest_seen[p] = max(self.highest_seen[p], m.other)
        if self.phase[p] not in (PREPARING, ACCEPTING) or m.number != self.number[p]:
            return
        self.phase[p] = BACKING_OFF
        self.retry_at[p] = self.now + self.retry[p]
        self.g.mark_node(p, "rejected")
        self.t.note(f"{self.g.label(self.proposers + m.acceptor)} has promised {m.other}, so it rejects proposal "
                    f"{m.number}: {self.g.label(p)} gives up this round and tries again in {self.retry[p]} ticks")

    def deliver(self, m: Message) -> None:
        self.show_link(m.proposer, m.acceptor)
        to_acceptor = m.kind in (PREPARE, ACCEPT)
        if to_acceptor and m.acceptor in self.down:
            return  # lost: the acceptor has crashed
        if to_acceptor:
            self.g.inspect(m.proposer, self.proposers + m.acceptor)
        else:
            self.g.inspect(self.proposers + m.acceptor, m.proposer)
        if m.kind == PREPARE:
            self.on_prepare(m)
        elif m.kind == PROMISE:
            self.on_promise(m)
        elif m.kind == ACCEPT:
            self.on_accept(m)
        elif m.kind == ACCEPTED:
            self.on_accepted(m)
        else:
            self.on_reject(m)

    def busy(self, starts: list[int]) -> bool:
        """Is there anything to see at this tick: a proposer starting, a message arriving?"""
        for p in range(self.proposers):
            if starts[p] == self.now or self.retry_at[p] == self.now:
                return True
        for m in self.in_flight:
            if m.arrives == self.now:
                return True
        return False

    def tick(self, starts: list[int]) -> None:
        """One unit of time: proposers that start or retry, then messages that arrive."""
        self.now += 1
        if self.busy(starts):
            self.t.set("time", self.now)
        for p in range(self.proposers):
            if starts[p] == self.now or (self.retry_at[p] == self.now and self.phase[p] == BACKING_OFF):
                self.prepare(p)
        arriving = [m for m in self.in_flight if m.arrives == self.now]
        self.in_flight = [m for m in self.in_flight if m.arrives != self.now]
        for m in arriving:
            self.deliver(m)


def paxos(g: TracedGraph, t: Tracer, values: list[int], starts: list[int], delays: list[list[int]], retry: list[int],
          down: list[int], ticks: int) -> Paxos:
    """Run for the given number of ticks and return the state. Proposer p starts at tick starts[p]
    (never if -1) and would like values[p] chosen."""
    px = Paxos(g, t, values, delays, retry, down)
    for _ in range(ticks):
        px.tick(starts)
    return px


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Preparing")
    t.legend("active", "Accepting")
    t.legend("done", "Learned")
    t.legend("rejected", "Backing off")
    t.legend("visited", "Promised")
    t.legend("path", "Accepted")
    t.legend("pivot", "Down")
    g = t.graph("cluster", input["graph"])
    paxos(g, t, input["values"], input["starts"], input["delays"], input["retry"], input["down"], input["ticks"])
