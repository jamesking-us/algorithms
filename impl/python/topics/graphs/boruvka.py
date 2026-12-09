"""Borůvka's algorithm: in every round, each component of the forest takes its cheapest edge to another component."""

from algoviz import TracedGraph, Tracer


def boruvka(g: TracedGraph, t: Tracer) -> tuple[list[tuple[int, int, float]], int]:
    """Return the edges of a minimum spanning forest, in the order they were added, and the number of rounds."""
    edges = g.edges()
    leader = list(range(g.size()))  # union-find: follow leader[] upwards to reach a component's root
    size = [1] * g.size()
    settled = [False] * len(edges)  # in the forest, or known to have both ends in one component
    chosen = []
    total = 0
    components = g.size()
    rounds = 0
    t.set("components", components)

    while components > 1:
        rounds += 1
        t.set("round", rounds)
        cheapest = [-1] * g.size()  # for each component's root, its cheapest edge out so far
        picks = [0] * len(edges)  # how many components have each edge as their cheapest
        for k in range(len(edges)):
            if settled[k]:
                continue
            u, v, weight = edges[k]
            g.inspect(u, v)
            root_u, root_v = find(leader, u), find(leader, v)
            if root_u == root_v:
                settled[k] = True
                g.mark_edge(u, v, "rejected")  # both ends are in one component now: never useful again
                continue
            for root in (root_u, root_v):
                best = cheapest[root]
                # Edges come in input order, so on equal weights the earlier edge stays: every component breaks ties alike.
                if best == -1 or weight < edges[best][2]:
                    if best != -1:
                        picks[best] -= 1
                        if picks[best] == 0:
                            g.mark_edge(edges[best][0], edges[best][1], "idle")
                    cheapest[root] = k
                    picks[k] += 1
                    if picks[k] == 1:
                        g.mark_edge(u, v, "frontier")

        if all(best == -1 for best in cheapest):
            t.note(
                f"No edge leaves any component: the graph is in {components} pieces, and each now has a spanning tree"
            )
            break
        for root in range(g.size()):
            k = cheapest[root]
            if k == -1:
                continue
            u, v, weight = edges[k]
            root_u, root_v = find(leader, u), find(leader, v)
            if root_u == root_v:
                continue  # the component at the other end picked this edge too, and it is already in
            union(leader, size, root_u, root_v)
            settled[k] = True
            chosen.append(edges[k])
            g.mark_edge(u, v, "tree")
            total += weight
            t.set("total weight", total)
            components -= 1
            t.set("components", components)
    return chosen, rounds


def find(leader: list[int], x: int) -> int:
    """Return the root of x's tree, pointing everything on the way straight at it."""
    if leader[x] != x:
        leader[x] = find(leader, leader[x])
    return leader[x]


def union(leader: list[int], size: list[int], a: int, b: int) -> None:
    """Join the trees rooted at a and b, hanging the smaller under the larger."""
    if size[a] < size[b]:
        a, b = b, a
    leader[b] = a
    size[a] += size[b]


def run(input: dict, t: Tracer) -> None:
    boruvka(t.graph("g", input["graph"]), t)
