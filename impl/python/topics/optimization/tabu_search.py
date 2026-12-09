"""Tabu search for maximum cut: always take the best move, even a bad one, but do not undo a recent move."""

from algoviz import TracedGraph, TracedGrid, TracedPlot, Tracer

SIDES = ["visited", "target"]  # how each side of the cut is coloured
GAIN = 0  # the table's columns
TABU = 1


def cut_weight(graph: TracedGraph, side: list[int]) -> int:
    """The total weight of the edges whose ends are on different sides."""
    total = 0
    for u, v, w in graph.edges():
        if side[u] != side[v]:
            total += int(w)
    return total


def gain_of(graph: TracedGraph, side: list[int], v: int) -> int:
    """How much the cut would grow if v changed sides: its uncut edges join the cut and its cut edges leave."""
    gain = 0
    for a, b, w in graph.edges():
        if a == v or b == v:
            other = b if a == v else a
            gain += int(w) if side[other] == side[v] else -int(w)
    return gain


class TabuSearch:
    def __init__(self, graph: TracedGraph, moves: TracedGrid, chart: TracedPlot, t: Tracer, side: list[int]) -> None:
        self.graph = graph
        self.moves = moves  # one row per node: what moving it would gain, and until when it may not move
        self.chart = chart
        self.t = t
        self.side = list(side)
        self.tabu_until = [0] * graph.size()  # node v may not move again before iteration tabu_until[v] + 1
        self.cut = cut_weight(graph, self.side)
        self.best = self.cut
        self.best_side = list(self.side)

    def choose(self, iteration: int) -> int:
        """The move with the largest gain that is not tabu, or that is tabu but would beat the best cut so far."""
        chosen = -1
        chosen_gain = 0
        for v in range(self.graph.size()):
            gain = self.moves.get(v, GAIN)
            tabu = iteration <= self.tabu_until[v]
            # Aspiration: a tabu move is allowed after all if it leads somewhere never reached before.
            allowed = not tabu or self.cut + gain > self.best
            if allowed and (chosen < 0 or gain > chosen_gain):
                chosen = v
                chosen_gain = gain
        return chosen

    def flip(self, v: int, iteration: int, tenure: int) -> None:
        """Move v to the other side, update the gains it changes and make moving it back tabu."""
        self.cut += self.moves.value(v, GAIN)
        self.side[v] = 1 - self.side[v]
        self.graph.mark_node(v, SIDES[self.side[v]])
        self.moves.set(v, GAIN, -self.moves.value(v, GAIN))
        for u in self.graph.neighbors(v):
            w = int(self.graph.weight(v, u))
            # The edge u-v has just joined the cut or left it, and the gain of moving u changes by twice its weight.
            if self.side[u] == self.side[v]:
                self.graph.mark_edge(v, u, "idle")
                self.moves.set(u, GAIN, self.moves.value(u, GAIN) + 2 * w)
            else:
                self.graph.mark_edge(v, u, "done")
                self.moves.set(u, GAIN, self.moves.value(u, GAIN) - 2 * w)
        if tenure > 0:
            self.tabu_until[v] = iteration + tenure
            self.moves.set(v, TABU, self.tabu_until[v])
            self.moves.mark(v, TABU, "rejected")

    def search(self, iterations: int, tenure: int) -> list[int]:
        """Make `iterations` moves and return the sides of the best cut seen."""
        self.chart.add("cut", 0, self.cut)
        self.chart.add("best", 0, self.best)
        for iteration in range(1, iterations + 1):
            self.t.set("iteration", iteration)
            v = self.choose(iteration)
            if v < 0:
                self.t.note("Every node is tabu: no move is allowed this time")
            else:
                if iteration <= self.tabu_until[v]:
                    self.t.note(f"Moving {self.graph.label(v)} is tabu, but it beats the best cut so far: aspiration allows it")
                elif self.moves.value(v, GAIN) < 0:
                    self.t.note(f"No move improves the cut. Take the least bad one: move {self.graph.label(v)}")
                self.flip(v, iteration, tenure)
                self.t.set("cut", self.cut)
            # Moves made `tenure` iterations ago stop being tabu.
            for u in range(self.graph.size()):
                if self.tabu_until[u] == iteration:
                    self.moves.clear(u, TABU)
                    self.moves.mark(u, TABU, "idle")
            if self.cut > self.best:
                self.best = self.cut
                self.best_side = list(self.side)
                self.t.set("best", self.best)
            self.chart.add("cut", iteration, self.cut)
            self.chart.add("best", iteration, self.best)
        return self.best_side


def run(input: dict, t: Tracer) -> None:
    graph = t.graph("graph", input["graph"])
    t.legend("visited", "Side 1")
    t.legend("target", "Side 2")
    t.legend("done", "In the cut")
    t.legend("rejected", "Tabu")
    n = graph.size()
    side = input["start"]
    for v in range(n):
        graph.mark_node(v, SIDES[side[v]])
    for u, v, _ in graph.edges():
        if side[u] != side[v]:
            graph.mark_edge(u, v, "done")
    moves = t.table("moves", [graph.label(v) for v in range(n)], ["gain", "tabu until"])
    for v in range(n):
        moves.set(v, GAIN, gain_of(graph, side, v))
    chart = t.plot("cut weight", ["cut", "best"], "iteration", "weight")
    search = TabuSearch(graph, moves, chart, t, side)
    t.set("cut", search.cut)
    t.set("best", search.best)
    best_side = search.search(input["iterations"], input["tenure"])

    if search.cut < search.best:
        t.note("Return to the best cut seen")
        for v in range(n):
            if best_side[v] != search.side[v]:
                graph.mark_node(v, SIDES[best_side[v]])
        for u, v, _ in graph.edges():
            if (best_side[u] != best_side[v]) != (search.side[u] != search.side[v]):
                graph.mark_edge(u, v, "done" if best_side[u] != best_side[v] else "idle")
    t.set("cut", search.best)
