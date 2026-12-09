"""Bidirectional search: breadth-first search from both ends at once, until the two meet."""

from algoviz import TracedGraph, Tracer


class Side:
    """One of the two searches: its queue, what it has reached, and how it got there."""

    def __init__(self, g: TracedGraph, t: Tracer, name: str, start: int, finished: str) -> None:
        self.queue = t.queue(name, of="g")
        self.parent = [-1] * g.size()
        self.dist = [-1] * g.size()  # -1: not reached by this search
        self.finished = finished  # the state its processed nodes are shown in
        self.processed = 0  # how many nodes it has taken out of its queue
        self.dist[start] = 0
        g.set_value(start, 0)
        g.mark_node(start, "frontier")
        self.queue.push(start)


def expand_layer(g: TracedGraph, side: Side, other: Side) -> tuple[int, int] | None:
    """Process every node now in the queue: one whole layer.

    Returns the edge (u, v) on which this search first touches a node of the other one.
    """
    for _ in range(side.queue.size()):
        u = side.queue.pop()
        side.processed += 1
        g.mark_node(u, "active")
        for v in g.neighbors(u):
            if other.dist[v] != -1:
                return u, v  # v belongs to the other search: the two have met
            if side.dist[v] == -1:
                side.dist[v] = side.dist[u] + 1
                side.parent[v] = u
                g.set_value(v, side.dist[v])
                g.mark_edge(u, v, "tree")
                g.mark_node(v, "frontier")
                side.queue.push(v)
        g.mark_node(u, side.finished)
    return None


def walk_back(side: Side, node: int) -> list[int]:
    """The nodes from `node` back to where this search started."""
    nodes = [node]
    while side.parent[nodes[-1]] != -1:
        nodes.append(side.parent[nodes[-1]])
    return nodes


def bidirectional_search(g: TracedGraph, t: Tracer, source: int, target: int) -> list[int]:
    """Return the nodes of a shortest path from source to target, or [] if there is none."""
    if source == target:
        g.mark_node(source, "path")
        return [source]
    forward = Side(g, t, "forward", source, "visited")
    backward = Side(g, t, "backward", target, "done")

    meeting = None
    turn, waiting = forward, backward
    while meeting is None and not turn.queue.empty() and not waiting.queue.empty():
        meeting = expand_layer(g, turn, waiting)
        t.set("nodes processed", forward.processed + backward.processed)
        turn, waiting = waiting, turn
    if meeting is None:
        t.note("One search has nothing left to explore, so no path joins the two ends")
        return []

    # The meeting edge has one end in each search: a was reached from the source, b from the target.
    a, b = meeting if forward.dist[meeting[0]] != -1 else (meeting[1], meeting[0])
    path = walk_back(forward, a)[::-1] + walk_back(backward, b)
    t.note(
        f"The searches meet on edge {g.label(a)} – {g.label(b)}: "
        f"{forward.dist[a]} + 1 + {backward.dist[b]} = {len(path) - 1} edges"
    )
    for k, node in enumerate(path):
        g.mark_node(node, "path")
        if k + 1 < len(path):
            g.mark_edge(node, path[k + 1], "path")
    return path


def nodes_processed_by_plain_search(g: TracedGraph, source: int, target: int) -> int:
    """How many nodes ordinary breadth-first search from the source takes out of its queue
    before it reaches the target, or before it gives up. Runs untraced, for comparison."""
    adjacent: list[list[int]] = [[] for _ in range(g.size())]
    for u, v, _ in g.edges():
        adjacent[u].append(v)
        adjacent[v].append(u)
    seen = [False] * g.size()
    seen[source] = True
    queue = [source]
    processed = 0
    while processed < len(queue) and not seen[target]:
        u = queue[processed]
        processed += 1
        for v in adjacent[u]:
            if not seen[v]:
                seen[v] = True
                queue.append(v)
    return processed


def run(input: dict, t: Tracer) -> None:
    g = t.graph("g", input["graph"])
    source, target = input["source"], input["target"]
    bidirectional_search(g, t, source, target)
    plain = nodes_processed_by_plain_search(g, source, target)
    t.note(f"Breadth-first search from {g.label(source)} alone would have processed {plain} nodes to learn the same")
