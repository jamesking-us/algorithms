"""Causal multi-head attention: several attention heads read the same sentence side by side, each
through its own query, key and value projections, so each can look for something different. The
causal mask hides every later token from every head: a model that writes text must not see ahead.

The projections are set by hand in the input so that each head's pattern is easy to name; a trained
model learns its own, and they are rarely this tidy."""

import math

from algoviz import TracedGrid, Tracer, fmath

ATTENDED = 25  # a weight of this many percent or more is highlighted


def project(matrix: list[list[float]], vector: list[float]) -> list[float]:
    """A projection matrix times an embedding."""
    out = []
    for row in matrix:
        total = 0.0
        for c in range(len(vector)):
            total += row[c] * vector[c]
        out.append(total)
    return out


def percent(weight: float) -> int:
    return math.floor(weight * 100.0 + 0.5)


def rounded(value: float) -> float:
    """The value to two decimal places, for display."""
    return math.floor(value * 100.0 + 0.5) / 100.0


def attend(x: list[list[float]], head: dict, causal: bool, weights: TracedGrid) -> list[list[float]]:
    """One head. Row i of `weights` says how much token i takes from each token; the result is
    the mix of the tokens' value vectors by those weights."""
    n = len(x)
    keys = [project(head["key"], row) for row in x]
    values = [project(head["value"], row) for row in x]
    mixed: list[list[float]] = []
    for i in range(n):
        query = project(head["query"], x[i])
        seen = i + 1 if causal else n  # the causal mask: token i sees tokens 0..i only

        # Scores are dot products of the query with each visible key; a softmax turns them into weights.
        scores = []
        for j in range(seen):
            dot = 0.0
            for c in range(len(query)):
                dot += query[c] * keys[j][c]
            scores.append(dot)
        largest = scores[0]
        for score in scores:
            largest = max(largest, score)
        raised = [fmath.exp(score - largest) for score in scores]
        total = 0.0
        for value in raised:
            total += value

        out = [0.0] * len(values[0])
        for j in range(seen):
            weight = raised[j] / total
            weights.set(i, j, percent(weight))
            if percent(weight) >= ATTENDED:
                weights.mark(i, j, "frontier" if j > i else "done")
            for c in range(len(out)):
                out[c] += weight * values[j][c]
        for j in range(seen, n):
            weights.mark(i, j, "rejected")
        mixed.append(out)
    return mixed


def run(input: dict, t: Tracer) -> None:
    t.legend("done", f"Weight of {ATTENDED}% or more")
    t.legend("rejected", "Masked: a later token")
    t.legend("frontier", "Looks at a later token")
    tokens = input["tokens"]
    n = len(tokens)
    x = input["embeddings"]  # one vector per token: its position and what kind of word it is
    heads = input["heads"]
    causal = input["causal"]
    t.set("causal mask", causal)
    tables = [t.table(head["name"], tokens, tokens) for head in heads]
    columns = []
    for h in range(len(heads)):
        for c in range(len(heads[h]["value"])):
            columns.append(f"{h + 1}.{c + 1}")
    output = t.table("output", tokens, columns)

    # Every head works alone on the same embeddings; the layer's output puts their results side by side.
    first = 0
    for h in range(len(heads)):
        t.set("head", heads[h]["name"])
        mixed = attend(x, heads[h], causal, tables[h])
        for i in range(n):
            for c in range(len(mixed[i])):
                output.set_real(i, first + c, rounded(mixed[i][c]))
        first += len(heads[h]["value"])
