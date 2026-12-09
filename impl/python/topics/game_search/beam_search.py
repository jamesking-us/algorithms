"""Beam search: breadth-first search that keeps only the few most promising states at each level."""

from algoviz import TracedGraph, Tracer


def beam_search(graph: TracedGraph, guess: list[int], start: int, goal: int, width: int, t: Tracer) -> list[int]:
    """Search outwards from `start` one level at a time, keeping at each level only the `width` states
    that look closest to the goal by the estimate `guess`. Returns a path to the goal, or [] if the
    beam runs dry: the states that would have led there were dropped on the way.
    """
    beam = t.queue("beam", of="map")
    candidates = t.priority_queue("candidates", of="map")
    seen = [False] * graph.size()
    parent = [-1] * graph.size()
    seen[start] = True
    beam.push(start)
    graph.mark_node(start, "active")
    level = 0
    if start == goal:
        return goal_path(graph, parent, start, goal, level, t)
    while not beam.empty():
        level += 1
        t.set("level", level)
        # Every state in the beam proposes the states one step on that have not been seen before.
        while not beam.empty():
            u = beam.pop()
            graph.mark_node(u, "visited")
            for v in graph.neighbors(u):
                if not seen[v]:
                    seen[v] = True
                    parent[v] = u
                    candidates.push(v, guess[v])
                    graph.mark_node(v, "frontier")
        # Only the best `width` of them go on; the rest are dropped for good.
        kept = 0
        while not candidates.empty():
            v = candidates.pop()
            if kept < width:
                kept += 1
                beam.push(v)
                graph.mark_node(v, "active")
                graph.mark_edge(parent[v], v, "tree")
                if v == goal:
                    return goal_path(graph, parent, start, goal, level, t)
            else:
                graph.mark_node(v, "rejected")
    t.note(f"The beam is empty after {level} levels: every way to the goal went through a state that was dropped")
    return []


def goal_path(graph: TracedGraph, parent: list[int], start: int, goal: int, level: int, t: Tracer) -> list[int]:
    """Follow the parents back from the goal and mark the path found."""
    path = [goal]
    while path[-1] != start:
        path.append(parent[path[-1]])
    path.reverse()
    for k, node in enumerate(path):
        graph.mark_node(node, "path")
        if k > 0:
            graph.mark_edge(path[k - 1], node, "path")
    t.note(f"The goal entered the beam at level {level}: a path of {len(path) - 1} steps")
    return path


def run(input: dict, t: Tracer) -> None:
    graph = t.graph("map", input["map"])
    guess = input["guess"]
    for node in range(graph.size()):
        graph.set_value(node, guess[node])
    graph.mark_node(input["goal"], "target")
    beam_search(graph, guess, input["start"], input["goal"], input["width"], t)
