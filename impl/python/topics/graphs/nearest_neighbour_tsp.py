"""Nearest-neighbour tour: always travel to the closest city not yet visited, then improve the tour with 2-opt."""

from algoviz import TracedGraph, Tracer


def tour_length(g: TracedGraph, tour: list[int]) -> int:
    """The length of the closed tour, including the leg from the last city back to the first."""
    total = 0
    for i in range(len(tour)):
        total += g.weight(tour[i], tour[(i + 1) % len(tour)])
    return total


def nearest_neighbour(g: TracedGraph, t: Tracer, start: int) -> list[int]:
    """Build a tour from start by always moving to the nearest unvisited city. Ties go to the earlier edge."""
    visited = [False] * g.size()
    tour = [start]
    visited[start] = True
    g.mark_node(start, "active")
    g.set_value(start, 1)
    current = start
    length = 0
    while len(tour) < g.size():
        nearest = -1
        for v in g.neighbors(current):
            if not visited[v] and (nearest == -1 or g.weight(current, v) < g.weight(current, nearest)):
                nearest = v
        g.mark_node(current, "done")
        g.mark_edge(current, nearest, "path")
        visited[nearest] = True
        tour.append(nearest)
        g.set_value(nearest, len(tour))
        g.mark_node(nearest, "active")
        length += g.weight(current, nearest)
        t.set("tour length", length)
        current = nearest
    g.mark_node(current, "done")
    g.mark_edge(current, start, "path")  # every city is visited: go home
    length += g.weight(current, start)
    t.set("tour length", length)
    return tour


def two_opt(g: TracedGraph, t: Tracer, tour: list[int]) -> None:
    """Exchange two legs of the tour for two shorter ones, again and again, until no exchange helps."""
    n = len(tour)
    length = tour_length(g, tour)
    improved = True
    while improved:
        improved = False
        for i in range(n - 2):
            for j in range(i + 2, n):
                if i == 0 and j == n - 1:
                    continue  # these two legs meet at the first city: there is nothing to exchange
                a, b = tour[i], tour[i + 1]
                c, d = tour[j], tour[(j + 1) % n]
                g.mark_edge(a, b, "active")
                g.mark_edge(c, d, "active")
                # Replace the legs a-b and c-d by a-c and b-d: is that shorter?
                g.inspect(a, c)
                g.inspect(b, d)
                change = g.weight(a, c) + g.weight(b, d) - g.weight(a, b) - g.weight(c, d)
                if change < 0:
                    g.mark_edge(a, b, "idle")
                    g.mark_edge(c, d, "idle")
                    g.mark_edge(a, c, "path")
                    g.mark_edge(b, d, "path")
                    tour[i + 1 : j + 1] = reversed(tour[i + 1 : j + 1])  # the cities from b to c, in reverse
                    for k in range(i + 1, j + 1):
                        g.set_value(tour[k], k + 1)
                    length += change
                    t.set("tour length", length)
                    improved = True
                else:
                    g.mark_edge(a, b, "path")
                    g.mark_edge(c, d, "path")


def plan_tour(g: TracedGraph, t: Tracer, start: int) -> list[int]:
    """Return a tour through every city, starting and ending at start."""
    tour = nearest_neighbour(g, t, start)
    greedy = tour_length(g, tour)
    t.set("nearest-neighbour length", greedy)
    t.note(f"The nearest-neighbour tour is {greedy} long. Now try every exchange of two legs")
    two_opt(g, t, tour)
    shorter = greedy - tour_length(g, tour)
    if shorter > 0:
        t.note(f"No exchange helps any more: 2-opt made the tour {shorter} shorter")
    else:
        t.note("No exchange helps: the nearest-neighbour tour was already 2-optimal")
    return tour


def run(input: dict, t: Tracer) -> None:
    g = t.graph("map", input["graph"])
    plan_tour(g, t, input["start"])
