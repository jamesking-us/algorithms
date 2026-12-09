"""Dial's algorithm: Dijkstra for small whole-number weights, with a ring of buckets in place of the priority queue."""

from algoviz import TracedBuckets, TracedGraph, Tracer

INFINITY = float("inf")


def find(buckets: TracedBuckets, bucket: int, node: int) -> int:
    """The position of node in a bucket."""
    i = 0
    while buckets.peek_key(bucket, i) != node:
        i += 1
    return i


def dial(g: TracedGraph, t: Tracer, source: int) -> list[float]:
    """Return the cost of the cheapest route from source to each node (infinity if none).

    Every weight must be a whole number from 0 to the largest weight C. A node waits in the bucket for
    its distance modulo C + 1: the distances waiting at any moment span at most C + 1 values, so each
    bucket only ever holds nodes at one distance.
    """
    largest = 0
    for _, _, w in g.edges():
        largest = max(largest, w)
    buckets = t.buckets("buckets", largest + 1)
    t.note(f"The largest weight is {largest}, so {largest + 1} buckets: a node at distance d waits in bucket d mod {largest + 1}")
    dist = [INFINITY] * g.size()
    parent = [-1] * g.size()

    dist[source] = 0
    g.set_value(source, 0)
    g.mark_node(source, "frontier")
    buckets.put(0, source, 0, label=g.label(source))
    waiting = 1
    d = 0  # the distance whose bucket is being emptied
    while waiting > 0:
        b = d % (largest + 1)
        t.set("distance", d)
        buckets.probe(b)
        while buckets.size(b) > 0:
            u = buckets.peek_key(b, 0)
            buckets.remove(b, 0)
            waiting -= 1
            g.mark_node(u, "active")
            for v in g.neighbors(u):
                candidate = d + g.weight(u, v)
                if candidate < dist[v]:
                    if dist[v] != INFINITY:  # v is waiting already: it moves to an earlier bucket
                        g.mark_edge(parent[v], v, "idle")
                        old = dist[v] % (largest + 1)
                        buckets.remove(old, find(buckets, old, v))
                        waiting -= 1
                    dist[v] = candidate
                    parent[v] = u
                    g.set_value(v, candidate)
                    g.mark_edge(u, v, "tree")
                    g.mark_node(v, "frontier")
                    buckets.put(candidate % (largest + 1), v, candidate, label=g.label(v))
                    waiting += 1
            g.mark_node(u, "done")
        d += 1
    return dist


def run(input: dict, t: Tracer) -> None:
    dial(t.graph("g", input["graph"]), t, input["source"])
