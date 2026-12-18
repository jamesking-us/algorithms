"""Packing a context window: each retrieved chunk costs tokens and has a relevance score, and the
prompt has a token budget. Three ways to choose: take chunks by score, take them by score per token,
or find the best set exactly with the 0/1 knapsack recurrence. The first two are quick and can be
wrong; the third is always right and costs a table.

The chunks, their token counts and their scores are made up: no retriever or model runs here."""

from algoviz import TracedArray, TracedGrid, Tracer

TOKENS, SCORE, PER_100, BY_SCORE, BY_DENSITY, OPTIMAL = 0, 1, 2, 3, 4, 5  # the columns of the chunks table
USED, TOTAL = 0, 1  # the columns of the results table


def ranked(chunks: list[list[int]], by_density: bool) -> list[int]:
    """The chunks from best to worst: by score, or by score per token. Equal ones stay in input order."""
    order: list[int] = []
    for i in range(len(chunks)):
        at = len(order)
        while at > 0 and better(chunks[i], chunks[order[at - 1]], by_density):
            at -= 1
        order.insert(at, i)
    return order


def better(a: list[int], b: list[int], by_density: bool) -> bool:
    """Is chunk a strictly better than chunk b? Densities are compared by cross-multiplying, with no division."""
    if by_density:
        return a[1] * b[0] > b[1] * a[0]
    return a[1] > b[1]


def greedy(chunks: list[list[int]], budget: int, by_density: bool, column: int, table: TracedGrid, t: Tracer) -> list[int]:
    """Go down the ranking and take every chunk that still fits."""
    chosen: list[int] = []
    left = budget
    for i in ranked(chunks, by_density):
        t.set("budget left", left)
        if table.get(i, TOKENS) <= left:
            left -= chunks[i][0]
            chosen.append(i)
            table.set_text(i, column, "in")
            table.mark(i, column, "done")
        else:
            table.set_text(i, column, "out")
            table.mark(i, column, "rejected")
    t.set("budget left", left)
    return chosen


def unit_of(chunks: list[list[int]], budget: int) -> int:
    """The largest number of tokens that divides every cost and the budget: the table needs one column per unit."""
    unit = budget
    for tokens, _ in chunks:
        a, b = unit, tokens
        while b != 0:
            a, b = b, a % b
        unit = a
    return unit


def optimal(chunks: list[list[int]], budget: int, unit: int, best: TracedArray, table: TracedGrid) -> list[int]:
    """The best set exactly. best[c] is the highest score reachable with c units of budget and the
    chunks seen so far; a chunk either leaves best[c] alone or improves it to best[c - cost] + score."""
    capacity = budget // unit
    took = [[False] * (capacity + 1) for _ in chunks]
    for i in range(len(chunks)):
        cost = chunks[i][0] // unit
        table.mark(i, TOKENS, "active")
        for c in range(capacity, cost - 1, -1):  # downwards, so that a chunk is not used twice
            with_chunk = best.peek(c - cost) + chunks[i][1]
            if with_chunk > best.peek(c):
                best.set(c, with_chunk)
                took[i][c] = True
        table.mark(i, TOKENS, "idle")

    # Walk back from the full budget to read off which chunks the best score used.
    chosen: list[int] = []
    c = capacity
    for i in range(len(chunks) - 1, -1, -1):
        if took[i][c]:
            chosen.append(i)
            c -= chunks[i][0] // unit
            table.set_text(i, OPTIMAL, "in")
            table.mark(i, OPTIMAL, "done")
        else:
            table.set_text(i, OPTIMAL, "out")
            table.mark(i, OPTIMAL, "rejected")
    chosen.reverse()
    return chosen


def report(results: TracedGrid, row: int, chunks: list[list[int]], chosen: list[int]) -> int:
    """Write a policy's tokens used and total score into the results table. Returns the score."""
    results.set(row, USED, sum(chunks[i][0] for i in chosen))
    score = sum(chunks[i][1] for i in chosen)
    results.set(row, TOTAL, score)
    return score


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "In the prompt")
    t.legend("rejected", "Left out")
    t.legend("target", "The best score possible")
    t.legend("frontier", "Below the best")
    names = [chunk[0] for chunk in input["chunks"]]
    chunks = [[chunk[1], chunk[2]] for chunk in input["chunks"]]
    budget = input["budget"]
    table = t.table("chunks", names, ["tokens", "score", "per 100", "by score", "by density", "optimal"])
    for i in range(len(chunks)):
        table.set(i, TOKENS, chunks[i][0])
        table.set(i, SCORE, chunks[i][1])
        table.set(i, PER_100, chunks[i][1] * 100 // chunks[i][0])
    results = t.table("results", ["greedy by score", "greedy by density", "optimal"], ["tokens used", "score"])
    t.set("budget", budget)

    by_score = report(results, 0, chunks, greedy(chunks, budget, False, BY_SCORE, table, t))
    by_density = report(results, 1, chunks, greedy(chunks, budget, True, BY_DENSITY, table, t))
    t.set("budget left", None)

    unit = unit_of(chunks, budget)
    best = t.array("best score by budget", [0] * (budget // unit + 1))
    t.note(f"The exact answer: one bar per {unit} tokens of budget, raised chunk by chunk")
    best_score = report(results, 2, chunks, optimal(chunks, budget, unit, best, table))

    results.mark(0, TOTAL, "target" if by_score == best_score else "frontier")
    results.mark(1, TOTAL, "target" if by_density == best_score else "frontier")
    results.mark(2, TOTAL, "target")
    missed = [name for name, score in (("by score", by_score), ("by density", by_density)) if score < best_score]
    if len(missed) == 0:
        t.note(f"Both greedy rules find the best score, {best_score}")
    else:
        t.note(f"The best score is {best_score}. Greedy {' and greedy '.join(missed)} missed it")
