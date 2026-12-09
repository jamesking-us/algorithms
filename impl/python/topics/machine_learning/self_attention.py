"""Self-attention: every token scores every other token, turns the scores into weights with a softmax, and takes the weighted mix of their values."""

from algoviz import TracedGrid, Tracer, fmath

SCALE = 0.5  # 1 / √d for vectors of d = 4 numbers, so that scores do not grow with the length of the vectors


def mark_row(table: TracedGrid, row: int, state: str) -> None:
    for c in range(table.cols()):
        table.mark(row, c, state)


def attention(
    queries: TracedGrid, keys: TracedGrid, values: TracedGrid,
    scores: TracedGrid, weights: TracedGrid, output: TracedGrid, t: Tracer, causal: bool,
) -> None:
    """Fill `output` row by row: row i is the mix of the value rows, weighted by how well query i matches each key.

    With `causal` a token may only look at itself and the tokens before it, as in a model that writes text.
    """
    n = queries.rows()
    d = queries.cols()
    for i in range(n):
        mark_row(queries, i, "active")
        seen = i + 1 if causal else n

        # Scores: the dot product of query i with every key, scaled by 1/√d.
        for j in range(n):
            if j >= seen:
                scores.mark(i, j, "rejected")  # a later token: masked out
                weights.mark(i, j, "rejected")
                continue
            dot = 0.0
            for c in range(d):
                dot += queries.real_value(i, c) * keys.real_value(j, c)
            scores.set_real(i, j, dot * SCALE)

        # Softmax along the row. Subtracting the largest score first keeps exp from overflowing
        # and changes nothing else: the common factor cancels when the row is divided by its sum.
        largest = scores.real_value(i, 0)
        for j in range(1, seen):
            largest = max(largest, scores.real_value(i, j))
        t.set("largest score", largest)
        total = 0.0
        for j in range(seen):
            raised = fmath.exp(scores.get_real(i, j) - largest)
            weights.set_real(i, j, raised)
            total += raised
        t.set("row sum", total)
        for j in range(seen):
            weights.set_real(i, j, weights.real_value(i, j) / total)

        # The output for token i: each value row times its weight, added up.
        for c in range(d):
            mixed = 0.0
            for j in range(seen):
                mixed += weights.real_value(i, j) * values.real_value(j, c)
            output.set_real(i, c, mixed)
        mark_row(queries, i, "idle")
    t.set("largest score", None)
    t.set("row sum", None)


def run(input: dict, t: Tracer) -> None:
    queries = t.grid("queries", input["queries"])
    keys = t.grid("keys", input["keys"])
    values = t.grid("values", input["values"])
    tokens = input["queries"]["row_labels"]
    scores = t.table("scores", tokens, tokens)
    weights = t.table("weights", tokens, tokens)
    output = t.table("output", tokens, input["values"]["col_labels"])
    t.set("causal", input["causal"])
    attention(queries, keys, values, scores, weights, output, t, input["causal"])
