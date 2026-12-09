"""Hierarchical clustering: start with every point on its own and keep merging the two closest clusters."""

import math

from algoviz import TracedGrid, TracedNode, TracedNodes, TracedPlane, Tracer

LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"


def squared_distance(plane: TracedPlane, a: int, b: int) -> float:
    dx = plane.x(a) - plane.x(b)
    dy = plane.y(a) - plane.y(b)
    return dx * dx + dy * dy


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def linked(linkage: str, a: float, b: float) -> float:
    """Single linkage keeps the nearer of two distances, complete linkage the farther."""
    if linkage == "single":
        return min(a, b)
    return max(a, b)


def beats(linkage: str, distance: float, best: float) -> bool:
    """Whether a distance is a better witness than the best so far: nearer for single linkage, farther for complete."""
    return distance < best if linkage == "single" else distance > best


def witnesses(plane: TracedPlane, linkage: str, first: list[int], second: list[int]) -> tuple[int, int]:
    """The two points, one from each cluster, whose distance is the clusters' linkage distance."""
    best = (first[0], second[0])
    best_distance = squared_distance(plane, first[0], second[0])
    for p in first:
        for q in second:
            distance = squared_distance(plane, p, q)
            if beats(linkage, distance, best_distance):
                best = (p, q)
                best_distance = distance
    return best


def agglomerate(
    plane: TracedPlane, table: TracedGrid, tree: TracedNodes, t: Tracer, points: list[int], linkage: str, clusters: int,
) -> list[list[int]]:
    """Merge clusters until `clusters` are left, and return them.

    The table keeps the distance between every two clusters, in the row of the lower-numbered
    one. When clusters i and j merge, the result takes row i, row j is emptied, and the new
    cluster's distance to every other cluster comes from the two old ones (Lance-Williams).
    """
    n = len(points)
    members = [[p] for p in points]
    roots: list[TracedNode | None] = [tree.create(1, LETTERS[i]) for i in range(n)]
    alive = [True] * n

    # Measure every pair once. Distances are squared: squaring keeps their order, so every merge is the same.
    for i in range(n):
        for j in range(i + 1, n):
            plane.pair(points[i], points[j])
            table.set_real(i, j, squared_distance(plane, points[i], points[j]))

    left = n
    merges = 0
    while left > clusters:
        # The closest two clusters still alive; the first such pair in reading order wins a tie.
        best_i = -1
        best_j = -1
        for i in range(n):
            for j in range(i + 1, n):
                if alive[i] and alive[j] and (best_i < 0 or table.real_value(i, j) < table.real_value(best_i, best_j)):
                    best_i = i
                    best_j = j
        distance = table.get_real(best_i, best_j)
        table.mark(best_i, best_j, "path")
        t.set("merge distance", distance)
        p, q = witnesses(plane, linkage, members[best_i], members[best_j])
        plane.pair(p, q)
        merges += 1
        plane.path("merge " + str(merges), [(plane.x(p), plane.y(p)), (plane.x(q), plane.y(q))])

        node = tree.create(len(members[best_i]) + len(members[best_j]), decimal(distance))
        node.set_child("a", roots[best_i])
        node.set_child("b", roots[best_j])
        roots[best_i] = node
        roots[best_j] = None
        members[best_i] = members[best_i] + members[best_j]
        alive[best_j] = False
        left -= 1

        # The merged cluster's distance to each other cluster, then row and column j are no longer needed.
        for c in range(n):
            if alive[c] and c != best_i:
                to_i = table.get_real(min(best_i, c), max(best_i, c))
                to_j = table.get_real(min(best_j, c), max(best_j, c))
                table.set_real(min(best_i, c), max(best_i, c), linked(linkage, to_i, to_j))
        for c in range(n):
            if alive[c] or c == best_i:
                table.clear(min(best_j, c), max(best_j, c))
        table.mark(best_i, best_j, "idle")

    result = []
    for i in range(n):
        if alive[i]:
            for p in members[i]:
                plane.group(p, len(result))
            result.append(members[i])
    return result


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Closest pair")
    plane = t.plane("data", input["plane"])
    points = []
    for x, y in input["points"]:
        points.append(plane.add(float(x), float(y), LETTERS[len(points)]))
    names = [LETTERS[i] for i in range(len(points))]
    table = t.table("distances", names, names)
    tree = t.nodes("dendrogram", "tree")
    t.set("linkage", input["linkage"])
    agglomerate(plane, table, tree, t, points, input["linkage"], input["clusters"])
