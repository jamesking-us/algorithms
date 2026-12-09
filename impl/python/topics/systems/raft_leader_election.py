"""Raft leader election: servers count time in terms. A follower that hears nothing from a leader
for a randomized timeout becomes a candidate for the next term, votes for itself and asks the
others for their votes. Each server votes at most once per term, so at most one candidate can win
a majority; the winner sends heartbeats that keep the others from starting elections. If the vote
splits, the candidates time out again, at different random moments, and the next term decides."""

from algoviz import Prng, TracedGraph, Tracer

FOLLOWER, CANDIDATE, LEADER, DOWN = 0, 1, 2, 3
VOTED_FOR, VOTES, TIMEOUT = 0, 1, 2  # the columns of the servers table
REQUEST, VOTE, HEARTBEAT = 0, 1, 2  # kinds of message


class Message:
    def __init__(self, kind: int, sender: int, receiver: int, term: int, granted: bool, arrives: int) -> None:
        self.kind = kind
        self.sender = sender
        self.receiver = receiver
        self.term = term
        self.granted = granted
        self.arrives = arrives


class Raft:
    def __init__(self, g: TracedGraph, t: Tracer, prng: Prng, timeout: int, spread: int, heartbeat: int,
                 delay: int) -> None:
        self.g = g
        self.t = t
        self.prng = prng
        self.timeout = timeout  # an election timeout lasts timeout + a random 0 .. spread - 1 ticks
        self.spread = spread
        self.heartbeat = heartbeat  # ticks between a leader's heartbeats
        self.delay = delay  # a message takes 1 .. delay ticks
        self.n = g.size()
        self.now = 0
        self.term = [0] * self.n
        self.role = [FOLLOWER] * self.n
        self.voted_for = [-1] * self.n
        self.votes = [0] * self.n
        self.deadline = [0] * self.n  # when the election timer fires
        self.next_heartbeat = [0] * self.n
        self.in_flight: list[Message] = []  # in the order they were sent
        self.servers = t.table("servers", [g.label(i) for i in range(self.n)], ["voted for", "votes", "timeout"])
        for i in range(self.n):
            g.set_value(i, 0)  # every server starts in term 0
            self.reset_timer(i)

    def reset_timer(self, i: int) -> None:
        """Wait a fresh random time before suspecting the leader is gone."""
        self.deadline[i] = self.now + self.timeout + self.prng.next_int(self.spread)
        self.servers.set(i, TIMEOUT, self.deadline[i])

    def send(self, kind: int, sender: int, receiver: int, granted: bool = False) -> None:
        arrives = self.now + 1 + self.prng.next_int(self.delay)
        self.in_flight.append(Message(kind, sender, receiver, self.term[sender], granted, arrives))

    def forget_vote(self, i: int) -> None:
        """Server i is in a new term and has not voted in it."""
        v = self.voted_for[i]
        if v == -1:
            return
        if v != i and self.voted_for[v] != i:
            self.g.mark_edge(i, v, "idle")
        self.voted_for[i] = -1
        self.servers.clear(i, VOTED_FOR)

    def adopt_term(self, i: int, term: int) -> None:
        """A message carries a newer term: adopt it and become a follower."""
        self.term[i] = term
        self.g.set_value(i, term)
        self.forget_vote(i)
        if self.role[i] != FOLLOWER:
            if self.role[i] == LEADER:
                self.reset_timer(i)
            self.role[i] = FOLLOWER
            self.g.mark_node(i, "idle")
            self.servers.clear(i, VOTES)

    def start_election(self, i: int) -> None:
        self.term[i] += 1
        self.g.set_value(i, self.term[i])
        self.forget_vote(i)
        self.role[i] = CANDIDATE
        self.g.mark_node(i, "frontier")
        self.voted_for[i] = i  # a candidate votes for itself
        self.servers.set(i, VOTED_FOR, i + 1)
        self.votes[i] = 1
        self.servers.set(i, VOTES, 1)
        self.reset_timer(i)
        for j in range(self.n):
            if j != i:
                self.send(REQUEST, i, j)

    def become_leader(self, i: int) -> None:
        self.role[i] = LEADER
        self.g.mark_node(i, "done")
        self.servers.clear(i, TIMEOUT)  # a leader does not wait for anyone
        self.t.note(f"{self.g.label(i)} has {self.votes[i]} of {self.n} votes: leader of term {self.term[i]}")
        self.next_heartbeat[i] = self.now

    def deliver(self, m: Message) -> None:
        r = m.receiver
        if self.role[r] == DOWN:
            return  # lost: nobody is listening
        self.g.inspect(m.sender, r)
        if m.term > self.term[r]:
            self.adopt_term(r, m.term)
        if m.kind == REQUEST:
            granted = m.term == self.term[r] and (self.voted_for[r] == -1 or self.voted_for[r] == m.sender)
            if granted:
                self.voted_for[r] = m.sender
                self.servers.set(r, VOTED_FOR, m.sender + 1)
                self.g.mark_edge(r, m.sender, "tree")
                self.reset_timer(r)
            self.send(VOTE, r, m.sender, granted)
        elif m.kind == VOTE:
            if self.role[r] == CANDIDATE and m.term == self.term[r] and m.granted:
                self.votes[r] += 1
                self.servers.set(r, VOTES, self.votes[r])
                if 2 * self.votes[r] > self.n:
                    self.become_leader(r)
        elif m.term == self.term[r]:  # a heartbeat from the leader of this term
            if self.role[r] == CANDIDATE:
                self.role[r] = FOLLOWER  # someone else won
                self.g.mark_node(r, "idle")
                self.servers.clear(r, VOTES)
            self.reset_timer(r)

    def busy(self, crashes: list[list[int]]) -> bool:
        """Is there anything to see at this tick: a message arriving, a timer firing, a crash?"""
        for m in self.in_flight:
            if m.arrives == self.now:
                return True
        for i in range(self.n):
            if self.role[i] in (FOLLOWER, CANDIDATE) and self.deadline[i] == self.now:
                return True
        for server, down, up in crashes:
            if down == self.now or up == self.now:
                return True
        return False

    def tick(self, crashes: list[list[int]]) -> None:
        """One unit of time: crashes and restarts, then messages that arrive, then timers that fire,
        then heartbeats that are due."""
        self.now += 1
        if self.busy(crashes):
            self.t.set("time", self.now)
        for server, down, up in crashes:
            if down == self.now:
                self.role[server] = DOWN
                self.g.mark_node(server, "rejected")
                self.servers.clear(server, VOTES)
                self.servers.clear(server, TIMEOUT)
                self.t.note(f"{self.g.label(server)} crashes")
            elif up == self.now:
                self.role[server] = FOLLOWER  # it remembers its term and its vote, nothing else
                self.g.mark_node(server, "idle")
                self.reset_timer(server)
                self.t.note(f"{self.g.label(server)} restarts as a follower in term {self.term[server]}")
        arriving = [m for m in self.in_flight if m.arrives == self.now]
        self.in_flight = [m for m in self.in_flight if m.arrives != self.now]
        for m in arriving:
            self.deliver(m)
        standing = [self.g.label(i) for i in range(self.n) if self.role[i] == FOLLOWER and self.deadline[i] == self.now]
        if len(standing) == 1:
            self.t.note(f"{standing[0]} hears from no leader before its timeout and stands for election")
        elif standing:
            self.t.note(f"{', '.join(standing)} hear from no leader before their timeouts and stand for election")
        retrying = [self.g.label(i) for i in range(self.n) if self.role[i] == CANDIDATE and self.deadline[i] == self.now]
        if retrying:
            self.t.note(f"Split vote: {', '.join(retrying)} won no majority in time and stand again in a new term")
        for i in range(self.n):
            if self.role[i] in (FOLLOWER, CANDIDATE) and self.deadline[i] == self.now:
                self.start_election(i)
        for i in range(self.n):
            if self.role[i] == LEADER and self.next_heartbeat[i] == self.now:
                for j in range(self.n):
                    if j != i:
                        self.send(HEARTBEAT, i, j)
                self.next_heartbeat[i] = self.now + self.heartbeat


def elect(g: TracedGraph, t: Tracer, seed: int, timeout: int, spread: int, heartbeat: int, delay: int,
          ticks: int, crashes: list[list[int]]) -> Raft:
    """Run the cluster for the given number of ticks and return it. crashes lists [server, tick it
    goes down, tick it comes back]."""
    raft = Raft(g, t, Prng(seed), timeout, spread, heartbeat, delay)
    for _ in range(ticks):
        raft.tick(crashes)
    return raft


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Candidate")
    t.legend("done", "Leader")
    t.legend("rejected", "Down")
    t.legend("tree", "Vote")
    g = t.graph("cluster", input["graph"])
    elect(g, t, input["seed"], input["timeout"], input["spread"], input["heartbeat"], input["delay"], input["ticks"],
          input["crashes"])
