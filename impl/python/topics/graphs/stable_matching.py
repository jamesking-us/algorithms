"""Stable matching (Gale-Shapley): free proposers propose in order of preference, and each receiver keeps the best offer so far."""

from algoviz import TracedGraph, TracedGrid, Tracer


class Matchmaking:
    """Proposers are nodes 0 to n - 1 of the graph and receivers nodes n to 2n - 1.

    proposer_ranks[p][r] is how proposer p ranks receiver r (1 is the favourite), and
    receiver_ranks[r][p] how receiver r ranks proposer p. Both are tables on screen.
    """

    def __init__(
        self, g: TracedGraph, t: Tracer, proposer_ranks: TracedGrid, receiver_ranks: TracedGrid
    ) -> None:
        self.g = g
        self.t = t
        self.n = g.size() // 2
        self.proposer_ranks = proposer_ranks
        self.receiver_ranks = receiver_ranks
        # Each proposer's receivers, favourite first, read off their row of the table.
        self.choices = [[0] * self.n for _ in range(self.n)]
        for p in range(self.n):
            for r in range(self.n):
                self.choices[p][proposer_ranks.value(p, r) - 1] = r
        self.next_choice = [0] * self.n  # how far down their list each proposer has gone
        self.partner = [-1] * g.size()  # the node each node is engaged to, or -1

    def run(self) -> tuple[list[int], int]:
        """Propose until everyone is engaged. Returns each proposer's receiver (0 to n - 1) and the number of proposals."""
        free = self.t.queue("free", of="g")
        for p in range(self.n):
            free.push(p)
        proposals = 0
        while not free.empty():
            p = free.pop()
            r = self.choices[p][self.next_choice[p]]  # the best receiver p has not yet proposed to
            self.next_choice[p] += 1
            receiver = self.n + r
            rank = self.proposer_ranks.get(p, r)
            self.g.inspect(p, receiver)
            proposals += 1
            self.t.set("proposals", proposals)
            offer = self.receiver_ranks.get(r, p)
            current = self.partner[receiver]
            if current == -1:
                self.engage(p, r, rank, offer)
                continue
            held = self.receiver_ranks.get(r, current)
            if offer < held:
                # The receiver trades up; the proposer left behind is free again and will try their next choice.
                self.partner[current] = -1
                self.g.mark_edge(current, receiver, "rejected")
                self.proposer_ranks.mark(current, r, "rejected")
                self.g.mark_node(current, "idle")
                self.g.set_value(current, None)
                free.push(current)
                self.engage(p, r, rank, offer)
            else:
                self.g.mark_edge(p, receiver, "rejected")
                self.proposer_ranks.mark(p, r, "rejected")
                free.push(p)
        return self.finish(), proposals

    def engage(self, p: int, r: int, rank: int, offer: int) -> None:
        """Proposer p and receiver r are engaged, for now. Each node shows how it ranks its partner."""
        receiver = self.n + r
        self.partner[p] = receiver
        self.partner[receiver] = p
        self.g.mark_edge(p, receiver, "frontier")
        self.g.mark_node(p, "visited")
        self.g.mark_node(receiver, "visited")
        self.g.set_value(p, rank)
        self.g.set_value(receiver, offer)

    def finish(self) -> list[int]:
        """Make the engagements final, and add up how each side ranks its partners."""
        proposer_total = 0
        receiver_total = 0
        matched = []
        for p in range(self.n):
            r = self.partner[p] - self.n
            matched.append(r)
            self.g.mark_edge(p, self.n + r, "path")
            self.proposer_ranks.mark(p, r, "done")
            self.receiver_ranks.mark(r, p, "done")
            self.g.mark_node(p, "done")
            self.g.mark_node(self.n + r, "done")
            proposer_total += self.proposer_ranks.value(p, r)
            receiver_total += self.receiver_ranks.value(r, p)
        self.t.set("proposers' ranks added up", proposer_total)
        self.t.set("receivers' ranks added up", receiver_total)
        return matched


def stable_matching(
    g: TracedGraph, t: Tracer, proposer_ranks: TracedGrid, receiver_ranks: TracedGrid
) -> tuple[list[int], int]:
    """Return each proposer's partner (0 to n - 1) in the proposer-optimal stable matching, and the number of proposals."""
    return Matchmaking(g, t, proposer_ranks, receiver_ranks).run()


def run(input: dict, t: Tracer) -> None:
    g = t.graph("g", input["graph"])
    proposer_ranks = t.grid("proposer ranks", input["proposer_ranks"])
    receiver_ranks = t.grid("receiver ranks", input["receiver_ranks"])
    stable_matching(g, t, proposer_ranks, receiver_ranks)
