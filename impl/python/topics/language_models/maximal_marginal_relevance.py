"""Maximal marginal relevance: rerank retrieved candidates so that the picks are relevant to the
query but not copies of each other. Each pick maximises lambda x relevance minus (1 - lambda) x
similarity to the most similar candidate already picked."""

from algoviz import TracedGrid, TracedPlane, Tracer

NAMES = "ABCDEFGHIJKLMNOP"
RELEVANCE, REPEAT, SCORE, PICK = 0, 1, 2, 3


def similarity(plane: TracedPlane, a: int, b: int) -> float:
    """1 for two points in the same place, falling towards 0 as they move apart: 1 / (1 + distance squared)."""
    dx = plane.x(a) - plane.x(b)
    dy = plane.y(a) - plane.y(b)
    return 1.0 / (1.0 + dx * dx + dy * dy)


def rerank(plane: TracedPlane, table: TracedGrid, query: int, points: list[int], weight: float, k: int) -> list[int]:
    """Pick k candidates one at a time, each the best trade of relevance against repeating an earlier pick.

    `weight` is lambda: 1 ranks by relevance alone, 0 by difference from the earlier picks alone.
    Of two candidates with equal scores the earlier is picked.
    """
    relevance: list[float] = []
    for i in range(len(points)):
        plane.pair(query, points[i])
        relevance.append(similarity(plane, query, points[i]))
        table.set_real(i, RELEVANCE, relevance[i])

    picked: list[int] = []
    taken = [False] * len(points)
    while len(picked) < k and len(picked) < len(points):
        best = -1
        best_score = 0.0
        for i in range(len(points)):
            if taken[i]:
                continue
            # How much candidate i repeats what is already picked: its similarity to the closest pick.
            repeat = 0.0
            closest = -1
            for p in picked:
                s = similarity(plane, points[i], points[p])
                if closest < 0 or s > repeat:
                    repeat = s
                    closest = p
            if closest >= 0:
                plane.pair(points[i], points[closest])
                table.set_real(i, REPEAT, repeat)
            score = weight * relevance[i] - (1.0 - weight) * repeat
            table.set_real(i, SCORE, score)
            if best < 0 or score > best_score:
                best = i
                best_score = score
        picked.append(best)
        taken[best] = True
        plane.mark(points[best], "path")
        table.set(best, PICK, len(picked))
        table.mark(best, PICK, "path")
    return picked


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("candidates", input["plane"])
    count = len(input["candidates"])
    table = t.table("scores", [NAMES[i] for i in range(count)], ["relevance", "repeats a pick", "score", "pick"])
    t.legend("path", "Picked")
    t.legend("target", "Query")
    points = []
    for i in range(count):
        points.append(plane.add(float(input["candidates"][i][0]), float(input["candidates"][i][1]), NAMES[i]))
    query = plane.add(float(input["query"][0]), float(input["query"][1]), "q", "diamond")
    plane.mark(query, "target")
    t.set("lambda", input["lambda"])
    t.set("k", input["k"])
    picked = rerank(plane, table, query, points, float(input["lambda"]), input["k"])
    t.set("picks", ", ".join(NAMES[i] for i in picked))
