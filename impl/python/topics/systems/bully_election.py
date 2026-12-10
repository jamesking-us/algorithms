"""Bully leader election: every process has a distinct id, and the live process with the highest id
should be coordinator. A process that finds the coordinator gone sends an election message to every
process with a higher id. Any of them that is alive answers, which tells the sender to stand aside,
and holds an election of its own. A process that hears no answer before its timeout has the highest
live id: it becomes coordinator and announces it to everyone below."""

from algoviz import Prng, TracedGraph, Tracer

IDLE, ELECTING, WAITING, COORDINATOR, DOWN = 0, 1, 2, 3, 4
ELECTION, ANSWER, ANNOUNCE = 0, 1, 2  # kinds of message
KIND_NAMES = ["election", "answer", "coordinator"]


class Message:
    def __init__(self, kind: int, sender: int, receiver: int, arrives: int) -> None:
        self.kind = kind
        self.sender = sender
        self.receiver = receiver
        self.arrives = arrives


class Bully:
    def __init__(self, g: TracedGraph, t: Tracer, prng: Prng, delay: int, timeout: int) -> None:
        self.g = g
        self.t = t
        self.prng = prng
        self.delay = delay  # a message takes 1 .. delay ticks
        self.timeout = timeout  # how long to wait for an answer: at least a round trip, 2 * delay
        self.n = g.size()  # process p has id p + 1
        self.now = 0
        self.state = [IDLE] * self.n
        self.coordinator = [self.n - 1] * self.n  # whom each process takes to be coordinator
        self.deadline = [-1] * self.n
        self.in_flight: list[Message] = []  # in the order they were sent
        for p in range(self.n):
            g.set_value(p, self.n)  # everyone starts out following the highest id
        self.state[self.n - 1] = COORDINATOR
        g.mark_node(self.n - 1, "done")

    def send(self, kind: int, sender: int, receiver: int) -> None:
        arrives = self.now + 1 + self.prng.next_int(self.delay)
        self.in_flight.append(Message(kind, sender, receiver, arrives))
        self.g.label_edge(sender, receiver, KIND_NAMES[kind])

    def show_link(self, u: int, v: int) -> None:
        """Label the link between u and v with the oldest message still on it, if any."""
        for m in self.in_flight:
            if (m.sender == u and m.receiver == v) or (m.sender == v and m.receiver == u):
                self.g.label_edge(u, v, KIND_NAMES[m.kind])
                return
        self.g.label_edge(u, v, None)

    def start_election(self, p: int) -> None:
        """Challenge every process with a higher id, and wait for an answer."""
        self.state[p] = ELECTING
        self.g.mark_node(p, "frontier")
        self.deadline[p] = self.now + self.timeout
        for q in range(p + 1, self.n):
            self.send(ELECTION, p, q)

    def become_coordinator(self, p: int) -> None:
        self.state[p] = COORDINATOR
        self.deadline[p] = -1
        self.coordinator[p] = p
        self.g.mark_node(p, "done")
        self.g.set_value(p, p + 1)
        for q in range(p):
            self.send(ANNOUNCE, p, q)

    def deliver(self, m: Message) -> None:
        self.show_link(m.sender, m.receiver)
        r = m.receiver
        if self.state[r] == DOWN:
            return  # lost: nobody is listening
        self.g.inspect(m.sender, r)
        if m.kind == ELECTION:
            self.send(ANSWER, r, m.sender)  # "I am alive and outrank you"
            if self.state[r] in (IDLE, COORDINATOR):
                self.start_election(r)
        elif m.kind == ANSWER:
            if self.state[r] == ELECTING:
                self.state[r] = WAITING  # someone higher is alive: wait for its announcement
                self.g.mark_node(r, "visited")
                self.deadline[r] = self.now + 2 * self.timeout  # the winner's own timeout and a round trip
        else:
            if m.sender < r:
                if self.state[r] in (IDLE, COORDINATOR):
                    self.t.note(f"{self.g.label(m.sender)} claims to be coordinator, but {self.g.label(r)} has a "
                                "higher id and challenges it")
                    self.start_election(r)
                return
            self.state[r] = IDLE
            self.deadline[r] = -1
            self.coordinator[r] = m.sender
            self.g.mark_node(r, "idle")
            self.g.set_value(r, m.sender + 1)

    def busy(self, crashes: list[list[int]], detections: list[list[int]]) -> bool:
        """Is there anything to see at this tick: a message arriving, a timer firing, a crash?"""
        for m in self.in_flight:
            if m.arrives == self.now:
                return True
        for p in range(self.n):
            if self.deadline[p] == self.now:
                return True
        for process, down, up in crashes:
            if down == self.now or up == self.now:
                return True
        for process, at in detections:
            if at == self.now:
                return True
        return False

    def tick(self, crashes: list[list[int]], detections: list[list[int]]) -> None:
        """One unit of time: crashes and restarts, then processes that notice the coordinator is gone,
        then messages that arrive, then timers that run out."""
        self.now += 1
        if self.busy(crashes, detections):
            self.t.set("time", self.now)
        for process, down, up in crashes:
            if down == self.now:
                self.state[process] = DOWN
                self.deadline[process] = -1
                self.g.mark_node(process, "rejected")
                self.t.note(f"{self.g.label(process)} crashes")
            elif up == self.now:
                self.t.note(f"{self.g.label(process)} restarts and holds an election at once")
                self.start_election(process)
        for process, at in detections:
            if at == self.now and self.state[process] == IDLE:
                self.t.note(f"{self.g.label(process)} gets no reply from coordinator "
                            f"{self.g.label(self.coordinator[process])} and starts an election")
                self.start_election(process)
        arriving = [m for m in self.in_flight if m.arrives == self.now]
        self.in_flight = [m for m in self.in_flight if m.arrives != self.now]
        for m in arriving:
            self.deliver(m)
        for p in range(self.n):
            if self.deadline[p] != self.now:
                continue
            if self.state[p] == ELECTING:
                self.t.note(f"No answer reached {self.g.label(p)} within {self.timeout} ticks: no live process outranks "
                            "it, so it is coordinator")
                self.become_coordinator(p)
            elif self.state[p] == WAITING:
                self.t.note(f"{self.g.label(p)} was answered but never told who won: the process above it must have "
                            "failed, so it starts again")
                self.start_election(p)


def elect(g: TracedGraph, t: Tracer, seed: int, delay: int, timeout: int, ticks: int, crashes: list[list[int]],
          detections: list[list[int]]) -> Bully:
    """Run the processes for the given number of ticks and return them. crashes lists [process, tick it
    goes down, tick it comes back or -1]; detections lists [process, tick it finds the coordinator gone]."""
    bully = Bully(g, t, Prng(seed), delay, timeout)
    for _ in range(ticks):
        bully.tick(crashes, detections)
    return bully


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Electing")
    t.legend("visited", "Outranked")
    t.legend("done", "Coordinator")
    t.legend("rejected", "Down")
    g = t.graph("processes", input["graph"])
    elect(g, t, input["seed"], input["delay"], input["timeout"], input["ticks"], input["crashes"], input["detections"])
