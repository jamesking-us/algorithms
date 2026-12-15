"""Embedding similarity search: rank texts by the cosine of the angle between each text's embedding
vector and the query's, and keep the k best. The vectors are given; a real system gets them from a model."""

from algoviz import TracedGrid, TracedPlane, Tracer

NAMES = "ABCDEFGHIJKLMNOP"
DOT, LENGTH2, COSINE, RANK = 0, 1, 2, 3


def square_root(x: float) -> float:
    """Newton's method with a fixed number of steps, so that every language gets the same digits."""
    if x <= 0.0:
        return 0.0
    root = x if x > 1.0 else 1.0
    for _ in range(40):
        root = 0.5 * (root + x / root)
    return root


def cosine(dot: float, length2: float, query_length2: float) -> float:
    """The cosine of the angle between two vectors, from their dot product and squared lengths."""
    if length2 * query_length2 <= 0.0:
        return 0.0  # a vector of length zero points nowhere: call it unrelated
    return dot / square_root(length2 * query_length2)


def more_similar(dot_a: float, length2_a: float, dot_b: float, length2_b: float) -> bool:
    """Is vector a at a smaller angle to the query than vector b?

    The query's length is the same on both sides, so this compares dot·|dot| / length², which is
    the cosine squared with its sign kept. Cross-multiplying leaves no division and no square root.
    """
    return dot_a * abs(dot_a) * length2_b > dot_b * abs(dot_b) * length2_a


def top_k(plane: TracedPlane, table: TracedGrid, query: int, points: list[int], k: int) -> list[int]:
    """The k vectors most similar to the query, most similar first. Of two equally similar, the earlier comes first."""
    qx = plane.x(query)
    qy = plane.y(query)
    query_length2 = qx * qx + qy * qy
    dots: list[float] = []
    lengths: list[float] = []
    best: list[int] = []
    for i in range(len(points)):
        plane.pair(query, points[i])
        x = plane.x(points[i])
        y = plane.y(points[i])
        dot = qx * x + qy * y
        length2 = x * x + y * y
        table.set_real(i, DOT, dot)
        table.set_real(i, LENGTH2, length2)
        table.set_real(i, COSINE, cosine(dot, length2, query_length2))
        dots.append(dot)
        lengths.append(length2 if length2 > 0.0 else 1.0)
        # Find where this vector belongs among the best found so far.
        place = len(best)
        while place > 0 and more_similar(dot, lengths[i], dots[best[place - 1]], lengths[best[place - 1]]):
            place -= 1
        if place < k:
            best.insert(place, i)
            plane.mark(points[i], "frontier")
            if len(best) > k:
                plane.mark(points[best[k]], "idle")
                best.pop()
    return best


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("embeddings", input["plane"])
    texts = input["texts"]
    rows = [f"{NAMES[i]}: {texts[i]['text']}" for i in range(len(texts))]
    table = t.table("similarity", rows, ["dot product", "length squared", "cosine", "rank"])
    t.legend("frontier", "Among the k best so far")
    t.legend("path", "In the top k")
    t.legend("target", "Query")
    points = []
    for i in range(len(texts)):
        x = float(texts[i]["vector"][0])
        y = float(texts[i]["vector"][1])
        points.append(plane.add(x, y, NAMES[i]))
        plane.path(f"vector {NAMES[i]}", [(0.0, 0.0), (x, y)])
    qx = float(input["query"]["vector"][0])
    qy = float(input["query"]["vector"][1])
    query = plane.add(qx, qy, "q", "diamond")
    plane.mark(query, "target")
    plane.path("query vector", [(0.0, 0.0), (qx, qy)], state="target")
    t.set("query", input["query"]["text"])
    t.set("k", input["k"])

    best = top_k(plane, table, query, points, input["k"])
    for rank in range(len(best)):
        i = best[rank]
        table.set(i, RANK, rank + 1)
        table.mark(i, RANK, "path")
        plane.mark(points[i], "path")
        plane.path(f"vector {NAMES[i]}", [(0.0, 0.0), (plane.x(points[i]), plane.y(points[i]))], state="path")
    t.set("top k", ", ".join(NAMES[i] for i in best))
