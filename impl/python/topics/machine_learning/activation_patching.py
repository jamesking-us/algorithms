"""Activation patching: find which parts of a network carry a behaviour by transplanting activations between two runs.

The network is run on a clean input and on a corrupted input that changes its answer. Then, for one
component at a time, the corrupted run is repeated with that component's activation overwritten by its
value from the clean run. How far the output moves back towards the clean output is that component's
share of the behaviour, on this pair of inputs. The network is small and fixed: its weights are the input.
"""

from algoviz import TracedGraph, TracedGrid, Tracer


class Network:
    """A feed-forward network given as a graph: an edge u -> v with weight w feeds w times u's activation into v.

    Nodes are listed so that every edge runs forward. A node with no incoming edge is an input. Every other
    node adds up what its edges bring and applies ReLU, except the last node, the output, which only adds.
    """

    def __init__(self, graph: TracedGraph) -> None:
        self.size = graph.size()
        self.incoming = [[] for _ in range(self.size)]
        for u, v, weight in graph.edges():
            self.incoming[v].append((u, weight))
        self.inputs = [v for v in range(self.size) if len(self.incoming[v]) == 0]
        self.output = self.size - 1

    def components(self) -> list[int]:
        """The units that can be patched: everything between the inputs and the output."""
        return [v for v in range(self.size) if len(self.incoming[v]) > 0 and v != self.output]

    def run(self, values: list[float], patch: dict[int, float]) -> list[float]:
        """Every node's activation for the given input values. A patched node takes the given value instead."""
        activation = [0.0] * self.size
        for k in range(len(self.inputs)):
            activation[self.inputs[k]] = float(values[k])
        for v in range(self.size):
            if v in patch:
                activation[v] = patch[v]
            elif len(self.incoming[v]) > 0:
                total = 0.0
                for u, weight in self.incoming[v]:
                    total += weight * activation[u]
                activation[v] = total if v == self.output or total > 0.0 else 0.0
        return activation


def show_forward(network: Network, graph: TracedGraph, shown: list[float | None], activation: list[float]) -> None:
    """Show a run node by node: each node's incoming edges light up, then its activation appears."""
    for v in range(network.size):
        for u, _ in network.incoming[v]:
            graph.inspect(u, v)
        graph.set_value(v, activation[v])
        shown[v] = activation[v]


def display(graph: TracedGraph, shown: list[float | None], activation: list[float]) -> None:
    """Put a run's activations beside the nodes, touching only those that differ from what is on screen."""
    for v in range(len(activation)):
        if shown[v] is None or shown[v] != activation[v]:
            graph.set_value(v, activation[v])
            shown[v] = activation[v]


def percent(share: float) -> int:
    """A share as a whole percentage, rounded half away from zero."""
    scaled = share * 100.0
    return int(scaled + 0.5) if scaled >= 0.0 else -int(-scaled + 0.5)


def patch_and_measure(network: Network, graph: TracedGraph, table: TracedGrid, row: int, units: list[int],
                      clean: list[float], corrupted: list[float], corrupted_input: list[float],
                      shown: list[float | None]) -> int:
    """Re-run the corrupted input with these units held at their clean values; record the share restored."""
    patch = {}
    for v in units:
        graph.mark_node(v, "pivot")
        patch[v] = clean[v]
    patched = network.run(corrupted_input, patch)
    display(graph, shown, patched)
    out = network.output
    table.set_real(row, 2, patched[out])
    restored = percent((patched[out] - corrupted[out]) / (clean[out] - corrupted[out]))
    table.set(row, 3, restored)
    for v in units:
        graph.mark_node(v, "idle")
    display(graph, shown, corrupted)
    return restored


def run(input: dict, t: Tracer) -> None:
    graph = t.graph("network", input["network"])
    network = Network(graph)
    t.legend("pivot", "Patched")
    components = network.components()
    groups = input["together"]
    rows = [graph.label(v) for v in components]
    for group in groups:
        rows.append("+".join(graph.label(v) for v in group))
    table = t.table("patching", rows, ["clean", "corrupted", "output", "restored %"])
    shown: list[float | None] = [None] * network.size
    out = network.output

    clean = network.run(input["clean"], {})
    show_forward(network, graph, shown, clean)
    for k in range(len(components)):
        table.set_real(k, 0, clean[components[k]])
    t.set("clean output", clean[out])

    t.note("The corrupted input: only the activations that change are rewritten")
    corrupted = network.run(input["corrupted"], {})
    display(graph, shown, corrupted)
    for k in range(len(components)):
        table.set_real(k, 1, corrupted[components[k]])
    t.set("corrupted output", corrupted[out])
    if clean[out] == corrupted[out]:
        t.note("Both inputs give the same output: there is no difference for a patch to restore")
        return

    single = []
    for k in range(len(components)):
        single.append(patch_and_measure(network, graph, table, k, [components[k]], clean, corrupted, input["corrupted"], shown))
    best = 0
    for k in range(len(components)):
        if single[k] > single[best]:
            best = k
    if len(components) > 0:
        t.note(f"Patching {rows[best]} alone restores {single[best]}% of the clean output")
    for k in range(len(groups)):
        row = len(components) + k
        together = patch_and_measure(network, graph, table, row, groups[k], clean, corrupted, input["corrupted"], shown)
        apart = 0
        for v in groups[k]:
            apart += single[components.index(v)]
        t.note(f"Patched together, {rows[row]} restore {together}%; their single patches add up to {apart}%")
