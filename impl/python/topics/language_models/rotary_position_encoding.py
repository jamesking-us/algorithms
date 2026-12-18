"""Rotary position encoding: a query at position m and a key at position n are each turned by an
angle proportional to their position before their dot product is taken. The product then depends
only on the distance n - m: move both by the same amount and the score does not change. Adding a
position vector instead, the older way, gives a score that changes when both are moved.

Only the position arithmetic is shown: the query and key vectors are given, no model computes them."""

import math

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

QUERY_AT, KEY_AT, DISTANCE = 0, 1, 2  # the first columns of the scores table; the score is in the last


def rounded(value: float) -> float:
    """The value to three decimal places, so that scores that differ only in the last bits read the same."""
    return math.floor(value * 1000.0 + 0.5) / 1000.0


def rotate(v: list[float], angle: float) -> list[float]:
    """The vector turned anticlockwise by `angle`."""
    c = fmath.cos(angle)
    s = fmath.sin(angle)
    return [v[0] * c - v[1] * s, v[0] * s + v[1] * c]


def rotary(v: list[float], position: int, theta: float) -> list[float]:
    """Rotary encoding: turn the vector by position * theta."""
    return rotate(v, position * theta)


def additive(v: list[float], position: int, theta: float) -> list[float]:
    """Absolute encoding: add the position's own vector, (cos, sin) of position * theta."""
    return [v[0] + fmath.cos(position * theta), v[1] + fmath.sin(position * theta)]


def encode(v: list[float], position: int, theta: float, mode: str) -> list[float]:
    return rotary(v, position, theta) if mode == "rotary" else additive(v, position, theta)


def score(pairs: list[dict], m: int, n: int, mode: str) -> float:
    """The attention score of a query at position m with a key at position n: the dot products of
    the encoded pairs, added up."""
    total = 0.0
    for pair in pairs:
        q = encode(pair["query"], m, pair["theta"], mode)
        k = encode(pair["key"], n, pair["theta"], mode)
        total += q[0] * k[0] + q[1] * k[1]
    return total


def compare(pairs: list[dict], cases: list[list[int]], mode: str,
            planes: list[TracedPlane], table: TracedGrid, chart: TracedPlot) -> list[float]:
    """Score every case, showing each pair's query and key where the encoding puts them."""
    dots = []
    for p in range(len(pairs)):
        q = planes[p].add(pairs[p]["query"][0], pairs[p]["query"][1], "q", "diamond")
        k = planes[p].add(pairs[p]["key"][0], pairs[p]["key"][1], "k")
        dots.append([q, k])
    last = table.cols() - 1  # the column of the score
    scores: list[float] = []
    for i in range(len(cases)):
        m = cases[i][0]
        n = cases[i][1]
        row = table.add_row(str(i + 1))
        table.set(row, QUERY_AT, m)
        table.set(row, KEY_AT, n)
        table.set(row, DISTANCE, n - m)
        for p in range(len(pairs)):
            q = encode(pairs[p]["query"], m, pairs[p]["theta"], mode)
            k = encode(pairs[p]["key"], n, pairs[p]["theta"], mode)
            planes[p].move(dots[p][0], q[0], q[1])
            planes[p].path("query", [(0.0, 0.0), (q[0], q[1])], state="pivot")
            planes[p].move(dots[p][1], k[0], k[1])
            planes[p].path("key", [(0.0, 0.0), (k[0], k[1])], state="tree")
            planes[p].pair(dots[p][0], dots[p][1])
            if len(pairs) > 1:
                table.set_real(row, DISTANCE + 1 + p, rounded(q[0] * k[0] + q[1] * k[1]))
        value = rounded(score(pairs, m, n, mode))
        scores.append(value)
        table.set_real(row, last, value)
        # Does this case score the same as an earlier one with the same distance between the positions?
        for j in range(i):
            if cases[j][1] - cases[j][0] == n - m:
                table.mark(row, last, "done" if scores[j] == value else "rejected")
                break
        chart.add("score", i + 1, value)
    return scores


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Query")
    t.legend("tree", "Key")
    t.legend("done", "Same distance, same score")
    t.legend("rejected", "Same distance, different score")
    pairs = input["pairs"]
    mode = input["mode"]
    planes = []
    columns = ["query at", "key at", "distance"]
    for p in range(len(pairs)):
        planes.append(t.plane("pair " + str(p + 1) if len(pairs) > 1 else "vectors", input["plane"]))
        if len(pairs) > 1:
            columns.append("pair " + str(p + 1))
    columns.append("score")
    table = t.table("scores", [], columns)
    chart = t.plot("score of each case", ["score"], "case", "score")
    t.set("encoding", mode)
    compare(pairs, input["cases"], mode, planes, table, chart)
