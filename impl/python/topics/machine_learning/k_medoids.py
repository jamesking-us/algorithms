"""k-medoids (PAM): pick k of the points as centres, then keep making the one swap of a centre for a point that lowers the total distance most."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer


def distance(plane: TracedPlane, a: int, b: int) -> float:
    """Manhattan distance: k-medoids works with any measure of dissimilarity, and this one needs no square root."""
    return abs(plane.x(a) - plane.x(b)) + abs(plane.y(a) - plane.y(b))


def nearest(plane: TracedPlane, point: int, medoids: list[int]) -> int:
    """The index of the medoid closest to the point; the earliest one if several are equally close."""
    best = 0
    for c in range(1, len(medoids)):
        if distance(plane, point, medoids[c]) < distance(plane, point, medoids[best]):
            best = c
    return best


def total_cost(plane: TracedPlane, points: list[int], medoids: list[int]) -> float:
    """What PAM reduces: the sum of the distances from every point to its nearest medoid."""
    total = 0.0
    for p in points:
        total += distance(plane, p, medoids[nearest(plane, p, medoids)])
    return total


def k_medoids(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, points: list[int], medoids: list[int], markers: list[int],
    max_swaps: int,
) -> list[int]:
    """Make the best improving swap until none improves. Return the medoids."""
    groups = [-1] * len(points)
    for swap in range(0, max_swaps + 1):
        # Everyone joins the nearest medoid; show the total distance this costs.
        for i in range(len(points)):
            group = nearest(plane, points[i], medoids)
            if group != groups[i]:
                groups[i] = group
                plane.group(points[i], group)
        cost = total_cost(plane, points, medoids)
        t.set("cost", cost)
        chart.add("cost", swap, cost)
        if swap == max_swaps:
            break

        # Try every swap of a medoid for a point that is not one, and remember the cheapest.
        best_cost = cost
        best_c = -1
        best_point = -1
        for c in range(len(medoids)):
            for p in points:
                if p in medoids:
                    continue
                plane.pair(medoids[c], p)
                trial = list(medoids)
                trial[c] = p
                trial_cost = total_cost(plane, points, trial)
                t.set("candidate cost", trial_cost)
                if trial_cost < best_cost:
                    best_cost = trial_cost
                    best_c = c
                    best_point = p
        t.set("candidate cost", None)
        if best_c < 0:
            t.note("No swap lowers the total distance: finished")
            break
        medoids[best_c] = best_point
        plane.move(markers[best_c], plane.x(best_point), plane.y(best_point))
    return medoids


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = [plane.add(float(x), float(y)) for x, y in input["points"]]
    chart = t.plot("cost", ["cost"], "swap", "total distance")

    # Start from k different points chosen at random.
    order = list(range(len(points)))
    Prng(input["seed"]).shuffle(order)
    medoids = []
    markers = []
    for c in range(input["k"]):
        medoid = points[order[c]]
        medoids.append(medoid)
        marker = plane.add(plane.x(medoid), plane.y(medoid), "medoid " + str(c + 1), "diamond")
        plane.group(marker, c)
        markers.append(marker)
    k_medoids(plane, chart, t, points, medoids, markers, input["max_swaps"])
