"""Routing: classify each incoming request and send it to the handler that specialises in its kind. The
classifier here is a stand-in for a model: it counts how many of the request's words are on each
route's keyword list, picks the highest count, and falls back to a default route when no count
reaches a threshold. Costs are illustrative."""

from algoviz import TracedGraph, TracedGrid, Tracer

ROUTER = 0  # node 0 of the graph; nodes 1 .. m are the routes, and the last node is the default


def keyword_score(words: list[str], keywords: list[str]) -> int:
    """How many of the words are keywords of a route. This is the whole of the stand-in classifier."""
    score = 0
    for word in words:
        if word in keywords:
            score += 1
    return score


def route_requests(g: TracedGraph, scores: TracedGrid, t: Tracer, keywords: list[list[str]], costs: list[int],
                   min_score: int, requests: list[str], expected: list[int]) -> tuple[list[int], int]:
    """Route every request. keywords[r] belongs to route node r + 1, costs[v] is what the handler at
    node v charges for one request, and expected[i] is the node request i was meant for. Return the
    node chosen for each request, and the total cost."""
    m = len(keywords)
    default = m + 1
    handled = [0] * (m + 2)
    chosen: list[int] = []
    cost = 0
    wrong = 0
    last = -1
    for i in range(len(requests)):
        if last >= 0:
            g.mark_node(last, "visited")
        row = scores.add_row(requests[i])
        words = requests[i].split()
        best = default
        best_score = 0
        for r in range(m):
            g.inspect(ROUTER, r + 1)
            score = keyword_score(words, keywords[r])
            scores.set(row, r, score)
            if score > best_score:  # a tie stays with the earlier route
                best_score = score
                best = r + 1
        if best_score < min_score:
            best = default  # too little evidence for any route
        g.mark_edge(ROUTER, best, "path")
        g.mark_node(best, "active")
        scores.mark(row, best - 1, "path")
        handled[best] += 1
        g.set_value(best, handled[best])
        cost += costs[best]
        t.set("cost", cost)
        if best != expected[i]:
            wrong += 1
            scores.mark(row, best - 1, "rejected")
            t.note(f"Misrouted: this request was meant for {g.label(expected[i])}, but the count sends it to {g.label(best)}")
        chosen.append(best)
        last = best
    dearest = 0
    for v in range(1, m + 2):
        dearest = max(dearest, costs[v])
    t.note(f"{len(requests) - wrong} of {len(requests)} requests reached the handler they were meant for. The cost is {cost}; "
           f"sending every request to the dearest handler would cost {len(requests) * dearest}")
    return chosen, cost


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Chosen route")
    t.legend("active", "Handling")
    t.legend("visited", "Has handled")
    t.legend("rejected", "Misrouted")
    g = t.graph("routes", input["graph"])
    scores = t.table("scores", [], [g.label(v) for v in range(1, g.size())])
    requests = [request["text"] for request in input["requests"]]
    expected = [request["expected"] for request in input["requests"]]
    route_requests(g, scores, t, input["keywords"], input["costs"], input["min_score"], requests, expected)
