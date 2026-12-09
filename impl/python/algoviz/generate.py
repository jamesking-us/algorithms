"""Random inputs for cross-language fuzz testing. Used only by topics' `generate` functions."""

from .prng import Prng


def random_graph(prng: Prng, max_nodes: int = 10, directed: bool = False, weighted: bool = False,
                 max_weight: int = 9) -> dict:
    """A random simple graph in the standard input shape, not necessarily connected."""
    n = 1 + prng.next_int(max_nodes)
    edges = []
    for u in range(n):
        for v in range(n) if directed else range(u + 1, n):
            if u != v and prng.next_int(100) < 30:
                edges.append([u, v, 1 + prng.next_int(max_weight)] if weighted else [u, v])
    prng.shuffle(edges)
    nodes = [{"label": str(i)} for i in range(n)]
    return {"directed": directed, "nodes": nodes, "edges": edges}
