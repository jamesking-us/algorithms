"""Belief propagation (sum-product): find the marginal probability of every variable of a graphical model
by passing messages along its edges. A message from i to j says, for each value of j, how well that value
fits everything on i's side of the edge. On a tree two sweeps give the exact marginals; on a graph with a
loop the same updates are simply repeated, and the answer is an approximation."""

from algoviz import TracedGraph, Tracer

Pair = list[float]  # a number for the value 0 and a number for the value 1


def normalised(weights: Pair) -> Pair:
    total = weights[0] + weights[1]
    return [weights[0] / total, weights[1] / total]


def two_places(p: float) -> str:
    """A probability as text with two decimals, the same in every language."""
    hundredths = int(p * 100.0 + 0.5)
    return f"{hundredths // 100}.{hundredths // 10 % 10}{hundredths % 10}"


def three_places(p: float) -> float:
    """A probability rounded to three decimals, for showing."""
    return int(p * 1000.0 + 0.5) / 1000.0


def cell_text(p: float) -> str:
    """A probability as text with three decimals and no leading zero, short enough for a table cell."""
    thousandths = int(p * 1000.0 + 0.5)
    if thousandths >= 1000:
        return "1"
    return f".{thousandths // 100}{thousandths // 10 % 10}{thousandths % 10}"


class Model:
    """Binary variables, each with its own evidence (a weight for 0 and for 1), and a table on every
    edge giving a weight to each pair of values of its two ends. The probability of a full assignment
    is proportional to the product of all those weights."""

    def __init__(self, evidence: list[Pair], edges: list[list], graph: TracedGraph) -> None:
        self.evidence = evidence
        self.ends = [(edge[0], edge[1]) for edge in edges]
        self.table = [edge[2] for edge in edges]  # table[e][value of first end][value of second end]
        self.graph = graph
        self.count = len(evidence)
        # Each edge carries two messages. Message 2e goes from its first end to its second, 2e + 1 back.
        self.source = []
        self.target = []
        for u, v in self.ends:
            self.source += [u, v]
            self.target += [v, u]
        self.message = [[0.5, 0.5] for _ in self.source]
        self.incoming: list[list[int]] = [[] for _ in evidence]  # the messages that arrive at each variable
        for m in range(len(self.source)):
            self.incoming[self.target[m]].append(m)

    def compatibility(self, m: int, from_value: int, to_value: int) -> float:
        """The edge's weight for the sender of message m having one value and the receiver another."""
        table = self.table[m // 2]
        return table[from_value][to_value] if m % 2 == 0 else table[to_value][from_value]

    def computed(self, m: int, messages: list[Pair]) -> Pair:
        """Message m worked out from the messages given. For each value of the receiver: sum, over
        the sender's values, of the sender's evidence, times the edge's weight, times every message
        the sender has received except the one from the receiver."""
        i = self.source[m]
        result = [0.0, 0.0]
        for to_value in range(2):
            for from_value in range(2):
                product = self.evidence[i][from_value] * self.compatibility(m, from_value, to_value)
                for other in self.incoming[i]:
                    if other != (m ^ 1):  # m ^ 1 is the message coming back along the same edge
                        product *= messages[other][from_value]
                result[to_value] += product
        return normalised(result)

    def belief(self, i: int) -> Pair:
        """A variable's marginal as the messages have it: its evidence times every incoming message."""
        weights = [self.evidence[i][0], self.evidence[i][1]]
        for m in self.incoming[i]:
            weights[0] *= self.message[m][0]
            weights[1] *= self.message[m][1]
        return normalised(weights)

    def send(self, m: int) -> None:
        """Compute one message from the current ones and show it on its edge."""
        self.message[m] = self.computed(m, self.message)
        self.graph.label_edge(self.source[m], self.target[m], two_places(self.message[m][1]))

    def show_beliefs(self) -> None:
        for i in range(self.count):
            self.graph.set_value(i, three_places(self.belief(i)[1]))

    def is_tree(self) -> bool:
        """Whether the graph is connected and has no loop: one edge fewer than it has variables."""
        if len(self.ends) != self.count - 1:
            return False
        reached = [False] * self.count
        reached[0] = True
        stack = [0]
        while stack:
            i = stack.pop()
            for m in self.incoming[i]:
                if not reached[self.source[m]]:
                    reached[self.source[m]] = True
                    stack.append(self.source[m])
        return all(reached)

    def collect(self, i: int, towards: int) -> None:
        """The first sweep: every variable below i sends towards i, then i sends towards the root.
        `towards` is the message i sends upwards, or -1 at the root."""
        for m in self.incoming[i]:
            if towards == -1 or m != (towards ^ 1):  # not the message from above
                self.collect(self.source[m], m)
        if towards != -1:
            self.send(towards)
            self.graph.mark_edge(self.source[towards], self.target[towards], "path")

    def distribute(self, i: int, towards: int) -> None:
        """The second sweep: i sends to every variable below it, and they pass it on downwards.
        `towards` is the message i sent upwards in the first sweep, or -1 at the root."""
        for m in self.incoming[i]:
            if towards == -1 or m != (towards ^ 1):
                down = m ^ 1  # the answer to the message that came up this edge
                self.send(down)
                self.graph.mark_edge(i, self.target[down], "path")
                self.distribute(self.target[down], m)

    def exact(self) -> list[float]:
        """The true probability that each variable is 1, by adding up all 2^n assignments."""
        total = 0.0
        ones = [0.0] * self.count
        for assignment in range(1 << self.count):
            weight = 1.0
            for i in range(self.count):
                weight *= self.evidence[i][(assignment >> i) & 1]
            for e, (u, v) in enumerate(self.ends):
                weight *= self.table[e][(assignment >> u) & 1][(assignment >> v) & 1]
            total += weight
            for i in range(self.count):
                if (assignment >> i) & 1 == 1:
                    ones[i] += weight
        return [weight / total for weight in ones]


def loopy(model: Model, max_rounds: int, tolerance: float, watch: int, truth: float, t: Tracer) -> int:
    """Repeat the message update on every edge, all messages at once from the round before, until
    no message moves by more than `tolerance`. Returns the rounds run, or -1 if it never settled."""
    chart = t.plot("belief", ["loopy belief", "exact"], "round", f"P({model.graph.label(watch)} = 1)")
    chart.add("loopy belief", 0, model.belief(watch)[1])
    chart.add("exact", 0, truth)
    for round_number in range(1, max_rounds + 1):
        t.set("round", round_number)
        fresh = [model.computed(m, model.message) for m in range(len(model.message))]
        change = 0.0
        for m in range(len(fresh)):
            moved = fresh[m][1] - model.message[m][1]
            if moved < 0.0:
                moved = -moved
            if moved > change:
                change = moved
            text = two_places(fresh[m][1])
            if round_number == 1 or text != two_places(model.message[m][1]):
                model.graph.label_edge(model.source[m], model.target[m], text)
        model.message = fresh
        model.show_beliefs()
        chart.add("loopy belief", round_number, model.belief(watch)[1])
        chart.add("exact", round_number, truth)
        if change < tolerance:
            return round_number
    return -1


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Message sent")
    t.legend("done", "Agrees with the exact answer")
    t.legend("target", "Differs from the exact answer")
    names = [variable["label"] for variable in input["variables"]]
    arcs = []
    for edge in input["edges"]:
        arcs.append([edge[0], edge[1]])
        arcs.append([edge[1], edge[0]])
    graph = t.graph("model", {"directed": True, "nodes": input["variables"], "edges": arcs})
    model = Model(input["evidence"], input["edges"], graph)
    table = t.table("marginals", names, ["evidence", "belief", "exact"])
    for i in range(model.count):
        table.set_text(i, 0, cell_text(normalised(model.evidence[i])[1]))
    truth = model.exact()
    if model.is_tree():
        t.note(f"The graph is a tree. First sweep: every variable sends towards {names[0]}, leaves first")
        model.collect(0, -1)
        t.note(f"Second sweep: {names[0]} sends back out, and each variable passes it on")
        model.distribute(0, -1)
        model.show_beliefs()
        summary = "Two sweeps, one message each way on every edge"
    else:
        t.note("The graph has a loop, so no order of sending finishes the job. Every edge starts with "
               "0.50 each way and all messages are updated together, round after round")
        rounds = loopy(model, input["max_rounds"], input["tolerance"], input["watch"], truth[input["watch"]], t)
        summary = f"The messages settled after {rounds} rounds" if rounds != -1 else (
            f"The messages were still moving after {input['max_rounds']} rounds")
    worst = 0.0
    for i in range(model.count):
        belief = model.belief(i)[1]
        table.set_text(i, 1, cell_text(belief))
        table.set_text(i, 2, cell_text(truth[i]))
        gap = belief - truth[i] if belief > truth[i] else truth[i] - belief
        table.mark(i, 1, "done" if gap < 0.0005 else "target")
        if gap > worst:
            worst = gap
    if worst < 0.0005:
        t.note(f"{summary}. Every belief equals the marginal found by adding up all {1 << model.count} assignments")
    elif worst < 0.01:
        t.note(f"{summary}. Every belief is within 0.01 of the marginal found by adding up all "
               f"{1 << model.count} assignments: close, but not exact")
    else:
        t.note(f"{summary}. The beliefs are off by up to {two_places(worst)} from the marginals found by "
               f"adding up all {1 << model.count} assignments")
