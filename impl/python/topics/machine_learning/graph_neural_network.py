"""Message passing in a graph network: every node repeatedly mixes its state with the mean of its neighbours'.

One round is one layer. Each node collects the mean of its neighbours' states (the message), combines it
with its own state through three weights shared by all nodes, and squashes the result with tanh. After k
rounds a node's state depends on everything within k hops, and on nothing further away. A readout then
labels each node by the sign of its state. The weights are given in the input: nothing is trained here.
"""

from algoviz import TracedGraph, TracedPlot, Tracer, fmath


class Layer:
    """The three numbers every node uses: for its own state, for the mean of its neighbours, and a bias."""

    def __init__(self, weights: dict) -> None:
        self.own = weights["self"]
        self.neighbours = weights["neighbours"]
        self.bias = weights["bias"]

    def update(self, state: float, message: float) -> float:
        return fmath.tanh(self.own * state + self.neighbours * message + self.bias)


def neighbour_lists(graph: TracedGraph) -> list[list[int]]:
    """Each node's neighbours, in input order, for the rounds that are not shown edge by edge."""
    lists = [[] for _ in range(graph.size())]
    for u, v, _ in graph.edges():
        lists[u].append(v)
        lists[v].append(u)
    return lists


def message_round(graph: TracedGraph, adjacent: list[list[int]], layer: Layer, states: list[float], detailed: bool) -> list[float]:
    """One round. Every node reads the states of the round before; none sees a neighbour's new state."""
    fresh = []
    for v in range(graph.size()):
        total = 0.0
        if detailed:
            for u in graph.neighbors(v):
                total += states[u]
        else:
            for u in adjacent[v]:
                total += states[u]
        count = len(adjacent[v])
        message = total / count if count > 0 else 0.0
        fresh.append(layer.update(states[v], message))
    return fresh


def read_out(state: float, margin: float) -> int:
    """The class a state stands for: 0 or 1 by its sign, or -1 when it is too close to zero to call."""
    if state > margin:
        return 0
    if state < -margin:
        return 1
    return -1


def show(graph: TracedGraph, states: list[float], shown: list[int], margin: float) -> None:
    """Write every node's state beside it and colour the node by what the readout would say now."""
    for v in range(graph.size()):
        graph.set_value(v, states[v])
        label = read_out(states[v], margin)
        if label != shown[v]:
            graph.mark_node(v, "done" if label == 0 else "target" if label == 1 else "idle")
            shown[v] = label


def spread(states: list[float]) -> tuple[float, float]:
    """The smallest and the largest state."""
    low = states[0]
    high = states[0]
    for s in states:
        low = min(low, s)
        high = max(high, s)
    return low, high


def run(input: dict, t: Tracer) -> None:
    graph = t.graph("graph", input["graph"])
    layer = Layer(input["weights"])
    margin = input["margin"]
    states = [float(x) for x in input["features"]]
    truth = input["truth"]
    adjacent = neighbour_lists(graph)
    t.legend("done", "Class A")
    t.legend("target", "Class B")
    chart = t.plot("states", ["largest", "smallest"], "round", "state")

    shown = [-1] * graph.size()
    t.set("round", 0)
    show(graph, states, shown, margin)
    low, high = spread(states)
    chart.add("largest", 0, high)
    chart.add("smallest", 0, low)

    rounds = input["rounds"]
    detail = input["detail"]
    for r in range(1, rounds + 1):
        t.set("round", r)
        states = message_round(graph, adjacent, layer, states, r <= detail)
        if r == detail and rounds > detail:
            t.note("Later rounds repeat exactly these steps: from here on only the new states are shown")
        show(graph, states, shown, margin)
        low, high = spread(states)
        chart.add("largest", r, high)
        chart.add("smallest", r, low)
        t.set("spread", high - low)

    correct = 0
    undecided = 0
    for v in range(graph.size()):
        label = read_out(states[v], margin)
        if label == -1:
            undecided += 1
        elif label == truth[v]:
            correct += 1
    t.set("correct", correct)
    t.set("undecided", undecided)
    wrong = graph.size() - correct - undecided
    if undecided > 0:
        t.note(f"After {rounds} rounds {undecided} nodes are still undecided: nothing has reached them, or it has faded")
    elif wrong > 0:
        t.note(f"After {rounds} rounds the states are nearly equal and {wrong} nodes carry the other community's label")
    else:
        t.note(f"After {rounds} rounds every node carries its own community's label")
