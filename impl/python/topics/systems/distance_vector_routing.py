"""Distance-vector routing: every router keeps its best known distance to every destination and the
neighbour that route goes through. In each round, routers whose distances changed send their whole
vector to their neighbours, and each router that hears something recomputes every distance as the
cheapest link cost plus that neighbour's distance (Bellman-Ford, run by the routers themselves).
Good news spreads quickly; after a link fails, routers can count to infinity, which is capped."""

from algoviz import TracedGraph, Tracer


def advertisement(dist: list[list[int]], via: list[list[int]], u: int, v: int, infinity: int,
                  poisoned_reverse: bool) -> list[int]:
    """The vector router u sends to neighbour v. With poisoned reverse, u tells v that destinations
    it reaches through v are unreachable, so v never routes back through u."""
    vector = list(dist[u])
    if poisoned_reverse:
        for d in range(len(vector)):
            if d != u and via[u][d] == v:
                vector[d] = infinity
    return vector


def mark_route(g: TracedGraph, via: list[list[int]], watch: int, u: int, v: int) -> None:
    """Show whether edge u-v carries a route to the watched destination: one way, both ways (a loop),
    or not at all."""
    there = via[u][watch] == v
    back = via[v][watch] == u
    g.mark_edge(u, v, "path" if there and back else "tree" if there or back else "idle")


def distance_vector(g: TracedGraph, t: Tracer, infinity: int, watch: int, changes: list[list[int]],
                    poisoned_reverse: bool, max_rounds: int) -> list[list[int]]:
    """Run rounds until no router's vector changes and no link change is left, or max_rounds.
    changes lists [round, u, v, cost]: at the start of that round link u-v gets the new cost; a cost
    of `infinity` takes the link down. Return every router's final distances."""
    n = g.size()
    labels = [g.label(u) for u in range(n)]
    table = t.table("distances", labels, labels)  # row u: router u's distance to each destination
    neighbours = [[] for _ in range(n)]
    for u, v, _ in g.edges():
        neighbours[u].append(v)
        neighbours[v].append(u)
    dist = [[infinity] * n for _ in range(n)]
    via = [[-1] * n for _ in range(n)]  # the neighbour each route goes through
    heard: list[list[list[int] | None]] = [[None] * n for _ in range(n)]  # heard[u][v]: v's last vector to u
    for u in range(n):
        dist[u][u] = 0
        via[u][u] = u
        table.set(u, u, 0)
    g.mark_node(watch, "target")
    g.set_value(watch, 0)

    advertise = list(range(n))  # at first every router sends its vector
    marked: list[list[int]] = []  # cells that changed in the last round
    rounds = 0
    next_change = 0
    while rounds < max_rounds:
        if not advertise:
            if next_change == len(changes):
                t.note(f"No vector changed in round {rounds}: the tables have converged")
                return dist
            t.note(f"No vector changed in round {rounds}: the tables have converged, until a link changes")
            rounds = max(rounds, changes[next_change][0] - 1)
        rounds += 1
        t.set("round", rounds)
        hears = [False] * n  # routers that must recompute

        while next_change < len(changes) and changes[next_change][0] <= rounds:
            _, u, v, cost = changes[next_change]
            next_change += 1
            g.set_weight(u, v, cost)
            if cost >= infinity:
                g.label_edge(u, v, "down")
                t.note(f"The link {labels[u]}-{labels[v]} goes down")
            else:
                g.label_edge(u, v, None)
                t.note(f"The link {labels[u]}-{labels[v]} now costs {cost}")
            hears[u] = True
            hears[v] = True
            for w in (u, v):
                if w not in advertise:
                    advertise.append(w)  # tell the new neighbour, if it is one, what it can reach
            advertise.sort()

        for u in advertise:
            for v in neighbours[u]:
                if g.weight(u, v) < infinity:
                    g.inspect(u, v)
                    heard[v][u] = advertisement(dist, via, u, v, infinity, poisoned_reverse)
                    hears[v] = True

        for r, c in marked:
            table.mark(r, c, "rejected" if dist[r][c] >= infinity else "idle")
        marked = []
        advertise = []
        for u in range(n):
            if not hears[u]:
                continue
            changed = False
            for d in range(n):
                if d == u:
                    continue
                best = infinity
                hop = -1
                for v in neighbours[u]:
                    cost = int(g.weight(u, v))
                    if cost >= infinity or heard[u][v] is None:
                        continue  # the link is down, or v has said nothing yet
                    candidate = min(cost + heard[u][v][d], infinity)
                    if candidate < best:
                        best = candidate
                        hop = v
                if best == dist[u][d] and hop == via[u][d]:
                    continue
                old = via[u][d]
                dist[u][d] = best
                via[u][d] = hop
                changed = True
                table.set(u, d, best)
                table.mark(u, d, "frontier")
                marked.append([u, d])
                if d == watch:
                    g.set_value(u, best)
                    if old != hop and old >= 0:
                        mark_route(g, via, watch, u, old)
                    if old != hop and hop >= 0:
                        mark_route(g, via, watch, u, hop)
            if changed:
                advertise.append(u)
    t.note(f"Stopped after {max_rounds} rounds")
    return dist


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Changed")
    t.legend("rejected", "Unreachable")
    t.legend("tree", "Route")
    t.legend("path", "Routing loop")
    t.legend("target", "Destination")
    g = t.graph("network", input["graph"])
    distance_vector(g, t, input["infinity"], input["watch"], input["changes"], input["poisoned_reverse"],
                    input["max_rounds"])
