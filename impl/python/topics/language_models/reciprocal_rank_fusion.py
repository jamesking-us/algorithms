"""Reciprocal rank fusion: merge a keyword ranking and a semantic ranking of the same documents.
Every list that returned a document gives it 1 / (k + its rank there); the sums decide the final order.
Only ranks are used, so the two searches' scores need not be on the same scale."""

from algoviz import TracedGrid, Tracer

SOURCES = ["keyword", "semantic"]
SCORE = [0, 2]  # the column of each search's own score
RANK = [1, 3]  # the column of the document's rank in each search
FUSED, FINAL = 4, 5
SHOWN = 1000.0  # the table shows fused scores times 1000: a cell has room for three digits


def ranking(scores: list[float]) -> list[int]:
    """The documents with a positive score, best first. Equal scores keep their original order."""
    order: list[int] = []
    for d in range(len(scores)):
        if scores[d] > 0.0:
            place = len(order)
            while place > 0 and scores[d] > scores[order[place - 1]]:
                place -= 1
            order.insert(place, d)
    return order


def fuse(table: TracedGrid, rankings: list[list[int]], k: float, documents: int) -> list[float]:
    """Each document's fused score: the sum of 1 / (k + rank) over the lists it appears in."""
    fused = [0.0] * documents
    for source in range(len(rankings)):
        for position in range(len(rankings[source])):
            d = rankings[source][position]
            rank = position + 1
            table.set(d, RANK[source], rank)
            fused[d] += 1.0 / (k + rank)
            table.set_real(d, FUSED, SHOWN * fused[d])
    return fused


def place_name(rank: int) -> str:
    return "not returned" if rank == 0 else f"rank {rank}"


def run(input: dict, t: Tracer) -> None:
    names = input["documents"]
    count = len(names)
    k = float(input["k"])
    table = t.table("fusion", names, ["keyword score", "keyword rank", "semantic score", "semantic rank", "fused x 1000", "final rank"])
    t.legend("path", "Winner")
    t.set("k", input["k"])

    # What each search reports. A score of 0 means that search did not return the document.
    scores = [[float(x) for x in input[source]] for source in SOURCES]
    for source in range(len(SOURCES)):
        for d in range(count):
            if scores[source][d] > 0.0:
                table.set_real(d, SCORE[source], scores[source][d])
            else:
                table.set_text(d, SCORE[source], "-")

    rankings = [ranking(scores[source]) for source in range(len(SOURCES))]
    fused = fuse(table, rankings, k, count)
    final = ranking(fused)
    for position in range(len(final)):
        table.set(final[position], FINAL, position + 1)
    if final:
        winner = final[0]
        table.mark(winner, FUSED, "path")
        table.mark(winner, FINAL, "path")
        places = [table.value(winner, RANK[source]) for source in range(len(SOURCES))]
        t.note(f"{names[winner]} wins: keyword {place_name(places[0])}, semantic {place_name(places[1])}")
