"""Repo map: choose which files of a repository to outline for the model. Files are nodes and an
edge runs from a file to each file it refers to. Rank the files by personalised PageRank, a walk
along the references that keeps restarting at the files in the conversation, then take outlines in
rank order until the token budget is full.

No language model runs here. The graph and the outlines are scripted, and a token is a word."""

from algoviz import TracedGraph, Tracer

DAMPING = 0.85  # the share of a file's rank that follows its references; the rest restarts
TOLERANCE = 0.0001  # stop when a round changes the ranks by less than this in total
MAX_ROUNDS = 100
SHOWN_ROUNDS = 2  # rounds recorded in full before the trace skips ahead
CHAT_WEIGHT = 50.0  # extra restart weight for a file in the conversation; every file has 1 to begin with


def count_words(text: str) -> int:
    """Tokens of an outline, counting a token as a word."""
    return sum(1 for word in text.split(" ") if word)


def restart_weights(n: int, conversation: list[int]) -> list[float]:
    """Where the walk restarts: mostly at the conversation's files, evenly everywhere without any."""
    weight = [1.0] * n
    for f in conversation:
        weight[f] += CHAT_WEIGHT
    total = 0.0
    for f in range(n):
        total += weight[f]
    return [weight[f] / total for f in range(n)]


def personalised_pagerank(g: TracedGraph, restart: list[float], t: Tracer) -> list[float]:
    """Rank every file. The ranks are positive and add up to 1."""
    n = g.size()
    links: list[list[int]] = [[] for _ in range(n)]  # the files each file refers to
    for u, v, _ in g.edges():
        links[u].append(v)
    rank = list(restart)
    for u in range(n):
        g.set_value(u, rank[u])
    rounds = 0
    change = 1.0
    while change >= TOLERANCE and rounds < MAX_ROUNDS:
        rounds += 1
        if rounds == SHOWN_ROUNDS + 1:
            t.note("Each round moves less than the one before. The trace skips ahead to the round where the ranks settle")
            t.pause()
        stranded = 0.0  # rank held by files that refer to nothing
        for u in range(n):
            if not links[u]:
                stranded += rank[u]
        new_rank = [(1.0 - DAMPING) * restart[v] + DAMPING * stranded * restart[v] for v in range(n)]
        for u in range(n):
            if links[u]:
                gift = DAMPING * rank[u] / len(links[u])
                for v in links[u]:
                    new_rank[v] += gift
        change = 0.0
        for u in range(n):
            change += abs(new_rank[u] - rank[u])
            rank[u] = new_rank[u]
            g.set_value(u, rank[u])
    t.resume()
    if rounds > SHOWN_ROUNDS:
        for u in range(n):
            g.set_value(u, rank[u])
    return rank


def by_rank(rank: list[float]) -> list[int]:
    """The files from highest rank to lowest, earlier file first among equals."""
    order: list[int] = []
    for f in range(len(rank)):
        at = len(order)
        while at > 0 and rank[order[at - 1]] < rank[f]:
            at -= 1
        order.insert(at, f)
    return order


def build_maps(g: TracedGraph, outlines: list[str], budget: int, conversations: list[dict], t: Tracer) -> list[list[int]]:
    """For each conversation in turn, the files whose outlines go in the map, best first."""
    n = g.size()
    tokens = [count_words(outline) for outline in outlines]
    names = [c["name"] for c in conversations]
    ranks = t.table("rank in thousandths", [g.label(f) for f in range(n)], names)
    repo_map = t.table("repo map", [], ["conversation", "tokens", "total"])
    t.set("token budget", budget)
    maps = []
    for c, conversation in enumerate(conversations):
        files = conversation["files"]
        if c > 0:
            for f in range(n):
                g.mark_node(f, "idle")
        t.set("conversation", conversation["name"])
        for f in files:
            g.mark_node(f, "target")
            ranks.mark(f, c, "target")
        rank = personalised_pagerank(g, restart_weights(n, files), t)
        for f in range(n):
            ranks.set(f, c, int(rank[f] * 1000.0 + 0.5))

        # Take outlines in rank order until the next one does not fit.
        chosen: list[int] = []
        used = 0
        for f in by_rank(rank):
            if f in files:
                continue  # the model already has the whole file
            if used + tokens[f] > budget:
                g.mark_node(f, "rejected")
                ranks.mark(f, c, "rejected")
                t.note(f"{g.label(f)} is next by rank, but its {tokens[f]} tokens would take the map past "
                       f"the budget of {budget}: the map is full at {used}")
                break
            used += tokens[f]
            chosen.append(f)
            g.mark_node(f, "done")
            ranks.mark(f, c, "done")
            row = repo_map.add_row(outlines[f])
            repo_map.set(row, 0, c + 1)
            repo_map.set(row, 1, tokens[f])
            repo_map.set(row, 2, used)
        t.set("map tokens", used)
        maps.append(chosen)
    return maps


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "In the conversation")
    t.legend("done", "In the map")
    t.legend("rejected", "Does not fit")
    g = t.graph("repo", input["graph"])
    build_maps(g, input["outlines"], input["budget"], input["conversations"], t)
