"""k-means: split points into k groups by moving each group's centroid to the mean of its points."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer


def squared_distance(plane: TracedPlane, a: int, b: int) -> float:
    """The squared straight-line distance between two points of the plane."""
    dx = plane.x(a) - plane.x(b)
    dy = plane.y(a) - plane.y(b)
    return dx * dx + dy * dy


def choose_centroids(plane: TracedPlane, points: list[int], k: int, prng: Prng) -> list[int]:
    """Initialisation: start each centroid on a different data point, chosen at random."""
    order = list(range(len(points)))
    prng.shuffle(order)
    centroids = []
    for c in range(k):
        start = points[order[c]]
        centroid = plane.add(plane.x(start), plane.y(start), f"centre {c + 1}", "diamond")
        plane.group(centroid, c)
        centroids.append(centroid)
    return centroids


def nearest(plane: TracedPlane, point: int, centroids: list[int]) -> int:
    """The index of the centroid closest to the point; the earliest one if several are equally close."""
    best = 0
    best_distance = 0.0
    for c in range(len(centroids)):
        plane.pair(point, centroids[c])
        distance = squared_distance(plane, point, centroids[c])
        if c == 0 or distance < best_distance:
            best = c
            best_distance = distance
    return best


def total_error(plane: TracedPlane, points: list[int], centroids: list[int], assignment: list[int]) -> float:
    """What k-means reduces: the sum of squared distances from every point to its own centroid."""
    total = 0.0
    for i in range(len(points)):
        total += squared_distance(plane, points[i], centroids[assignment[i]])
    return total


def k_means(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, points: list[int], centroids: list[int], max_rounds: int
) -> list[int]:
    """Move the centroids until no point changes group. Return the group of each point."""
    assignment = [-1] * len(points)
    for round in range(1, max_rounds + 1):
        t.set("round", round)
        # Assignment step: every point joins the group of its nearest centroid.
        changed = 0
        for i in range(len(points)):
            group = nearest(plane, points[i], centroids)
            if group != assignment[i]:
                assignment[i] = group
                plane.group(points[i], group)
                changed += 1
        t.set("changed", changed)
        chart.add("error", round, total_error(plane, points, centroids, assignment))
        if changed == 0:
            t.note("No point changed group, so no centroid will move: finished")
            break

        # Update step: every centroid moves to the mean of its group.
        for c in range(len(centroids)):
            sum_x = 0.0
            sum_y = 0.0
            count = 0
            for i in range(len(points)):
                if assignment[i] == c:
                    sum_x += plane.x(points[i])
                    sum_y += plane.y(points[i])
                    count += 1
            if count == 0:
                continue  # a centroid that lost all its points stays where it is
            mean_x = sum_x / count
            mean_y = sum_y / count
            if mean_x != plane.x(centroids[c]) or mean_y != plane.y(centroids[c]):
                plane.move(centroids[c], mean_x, mean_y)
    return assignment


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = [plane.add(float(x), float(y)) for x, y in input["points"]]
    chart = t.plot("error", ["error"], "round", "squared distance")
    centroids = choose_centroids(plane, points, input["k"], Prng(input["seed"]))
    k_means(plane, chart, t, points, centroids, input["max_rounds"])
