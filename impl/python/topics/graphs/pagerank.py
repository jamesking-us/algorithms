"""PageRank: a page is important if important pages link to it. Repeat the sharing-out until the ranks settle."""

from algoviz import TracedGraph, Tracer

DAMPING = 0.85  # the share of a page's rank that follows its links; the rest is spread over all pages
TOLERANCE = 0.001  # stop when a round changes the ranks by less than this in total
MAX_ROUNDS = 100


def pagerank(g: TracedGraph, t: Tracer) -> list[float]:
    """Return the rank of every page. The ranks are positive and add up to 1."""
    n = g.size()
    links: list[list[int]] = [[] for _ in range(n)]  # the pages each page links to
    for u, v, _ in g.edges():
        links[u].append(v)
    for u in range(n):
        if not links[u]:
            t.note(f"{g.label(u)} links to nothing. Its rank is shared among all pages, as if it linked to every one")

    rank = [1.0 / n] * n
    for u in range(n):
        g.set_value(u, rank[u])
    chart = t.plot("change", ["total change"], "round", "total change")
    t.set("tolerance", TOLERANCE)
    rounds = 0
    change = 1.0
    while change >= TOLERANCE and rounds < MAX_ROUNDS:
        rounds += 1
        t.set("round", rounds)
        stranded = 0.0  # rank held by pages with no links
        for u in range(n):
            if not links[u]:
                stranded += rank[u]
        # Every page starts the round with the same small amount, whoever links to it.
        share = (1.0 - DAMPING) / n + DAMPING * stranded / n
        new_rank = [share] * n
        for u in range(n):
            if links[u]:
                gift = DAMPING * rank[u] / len(links[u])
                for v in links[u]:
                    if rounds == 1:
                        g.inspect(u, v)
                    new_rank[v] += gift

        change = 0.0
        for u in range(n):
            change += abs(new_rank[u] - rank[u])
            rank[u] = new_rank[u]
            g.set_value(u, rank[u])
        chart.add("total change", rounds, change)

    if change < TOLERANCE:
        t.note(f"The last round moved less than the tolerance in total: the ranks have settled after {rounds} rounds")
    return rank


def run(input: dict, t: Tracer) -> None:
    pagerank(t.graph("g", input["graph"]), t)
