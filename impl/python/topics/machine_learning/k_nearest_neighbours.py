"""k-nearest neighbours: classify a new point by a vote among the k labelled points closest to it."""

import math

from algoviz import TracedPlane, Tracer, fmath


def squared_distance(plane: TracedPlane, a: int, b: int) -> float:
    """The squared straight-line distance between two points of the plane."""
    dx = plane.x(a) - plane.x(b)
    dy = plane.y(a) - plane.y(b)
    return dx * dx + dy * dy


def k_nearest(plane: TracedPlane, query: int, points: list[int], k: int) -> list[int]:
    """The indices of the k points nearest the query, nearest first. Of two equally near, the earlier comes first."""
    nearest: list[int] = []
    distances: list[float] = []
    for i in range(len(points)):
        plane.pair(query, points[i])
        distance = squared_distance(plane, query, points[i])
        # Find where this point belongs among the nearest found so far.
        place = len(nearest)
        while place > 0 and distance < distances[place - 1]:
            place -= 1
        if place < k:
            nearest.insert(place, i)
            distances.insert(place, distance)
            plane.mark(points[i], "frontier")
            if len(nearest) > k:
                plane.mark(points[nearest[k]], "idle")
                nearest.pop()
                distances.pop()
    return nearest


def circle(cx: float, cy: float, radius: float) -> list[tuple[float, float]]:
    """Positions around a circle, close enough together to draw it."""
    sides = 48
    around = []
    for s in range(sides):
        angle = 2.0 * fmath.PI * s / sides
        around.append((cx + radius * fmath.cos(angle), cy + radius * fmath.sin(angle)))
    return around


def classify(plane: TracedPlane, t: Tracer, query: int, points: list[int], labels: list[int], k: int) -> int:
    """Return the class most common among the k nearest points. A tie goes to the tied class with the nearest point."""
    neighbours = k_nearest(plane, query, points, k)
    farthest = points[neighbours[-1]]
    reach = math.sqrt(squared_distance(plane, query, farthest))
    plane.path("reach", circle(plane.x(query), plane.y(query), reach), closed=True)
    plane.mark_all([points[i] for i in neighbours], "idle")

    votes = [0] * (max(labels) + 1)
    for i in neighbours:
        plane.probe(points[i])
        votes[labels[i]] += 1
        t.set(f"votes for group {labels[i] + 1}", votes[labels[i]])

    winner = labels[neighbours[0]]
    for i in neighbours:  # nearest first, so on equal votes the nearer class is kept
        if votes[labels[i]] > votes[winner]:
            winner = labels[i]
    plane.group(query, winner)
    return winner


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = []
    labels = []
    for x, y, label in input["points"]:
        point = plane.add(float(x), float(y))
        plane.group(point, label)
        points.append(point)
        labels.append(label)
    query = plane.add(float(input["query"][0]), float(input["query"][1]), "query", "diamond")
    t.set("k", input["k"])
    classify(plane, t, query, points, labels, input["k"])
