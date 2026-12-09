"""Label propagation: every node keeps taking the label most common among its neighbours, until the labels settle into communities."""

from algoviz import Prng, TracedGraph, Tracer

MAX_ROUNDS = 10
COLOURS = ["done", "path", "visited", "pivot", "frontier", "target"]  # how the communities are coloured at the end


def most_common(g: TracedGraph, label: list[int], u: int) -> list[int]:
    """The labels that the most neighbours of u carry, smallest first. Empty if u has no neighbours."""
    count = [0] * g.size()
    for v in g.neighbors(u):
        count[label[v]] += 1
    best = max(count)
    return [l for l in range(g.size()) if best > 0 and count[l] == best]


def settled(g: TracedGraph, label: list[int]) -> bool:
    """Whether every node already carries one of the labels most common among its neighbours. Untraced."""
    for u in range(g.size()):
        count = [0] * g.size()
        for v, w, _ in g.edges():
            if v == u:
                count[label[w]] += 1
            elif w == u:
                count[label[v]] += 1
        if max(count) > 0 and count[label[u]] < max(count):
            return False
    return True


def label_propagation(g: TracedGraph, t: Tracer, prng: Prng) -> list[int]:
    """Return a community label for every node of an undirected graph: the number of the node it came from."""
    n = g.size()
    label = list(range(n))  # every node starts in a community of its own
    for v in range(n):
        g.set_value(v, v)
    inside = [False] * len(g.edges())  # which edges are shown as joining two nodes of one community
    order = list(range(n))
    stable = False
    for round in range(1, MAX_ROUNDS + 1):
        t.set("round", round)
        prng.shuffle(order)  # a fresh random order each round, so that no node always speaks last
        t.set("order", " ".join(g.label(u) for u in order))
        for u in order:
            g.mark_node(u, "active")
            best = most_common(g, label, u)
            if best:
                choice = best[0] if len(best) == 1 else best[prng.next_int(len(best))]  # a tie is settled at random
                if choice != label[u]:
                    label[u] = choice
                    g.set_value(u, choice)
            g.mark_node(u, "idle")
        for k, (u, v, _) in enumerate(g.edges()):
            if inside[k] != (label[u] == label[v]):
                inside[k] = label[u] == label[v]
                g.mark_edge(u, v, "tree" if inside[k] else "idle")
        if settled(g, label):
            t.note(f"After round {round} every node has a label that most of its neighbours share: stop")
            stable = True
            break
    if not stable:
        t.note(f"Still not settled after {MAX_ROUNDS} rounds: stop anyway")
    colour_communities(g, t, label)
    return label


def colour_communities(g: TracedGraph, t: Tracer, label: list[int]) -> None:
    """Give each community a colour, in order of its lowest-numbered node."""
    seen: list[int] = []
    for v in range(g.size()):
        if label[v] not in seen:
            seen.append(label[v])
            if len(seen) <= len(COLOURS):
                t.legend(COLOURS[len(seen) - 1], f"Community {len(seen)}")
        k = seen.index(label[v])
        if k < len(COLOURS):
            g.mark_node(v, COLOURS[k])
    t.set("communities", len(seen))


def run(input: dict, t: Tracer) -> None:
    t.legend("tree", "Inside a community")
    label_propagation(t.graph("g", input["graph"]), t, Prng(input["seed"]))
