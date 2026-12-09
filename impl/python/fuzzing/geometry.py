from algoviz import Prng

from . import generator


def square(size: int) -> dict:
    return {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size}


def distinct_points(prng: Prng, count: int, size: int) -> list[list[int]]:
    """Distinct points with whole-number coordinates in 0..size, so every cross product is exact."""
    points: list[list[int]] = []
    while len(points) < count:
        point = [prng.next_int(size + 1), prng.next_int(size + 1)]
        if point not in points:
            points.append(point)
    return points


@generator("geometry/graham-scan", "geometry/jarvis-march")
def point_cloud(prng: Prng) -> dict:
    """1 to 14 distinct points on a small grid, where collinear triples are common.

    One time in six every point is on one line; one time in four the coordinates are halved,
    which keeps them exact in binary but makes them fractions.
    """
    size = [2, 4, 9][prng.next_int(3)]
    count = 1 + prng.next_int(min(14, (size + 1) * (size + 1)))
    points = distinct_points(prng, count, size)
    if prng.next_int(6) == 0:
        slope = prng.next_int(3)  # 0 is a horizontal line, 1 a diagonal, 2 a steep one
        xs: list[int] = []
        for x, _ in points:
            if x not in xs:
                xs.append(x)
        points = [[x, slope * x] for x in xs]
    if prng.next_int(4) == 0:
        points = [[x / 2, y / 2] for x, y in points]
    return {"plane": square(2 * size), "points": points}


@generator("geometry/segment-intersection-test")
def segment_pairs(prng: Prng) -> dict:
    """1 to 5 pairs of segments with ends on a small grid: touching, collinear and zero-length ones abound."""
    size = [2, 3, 6][prng.next_int(3)]
    pairs = []
    for _ in range(1 + prng.next_int(5)):
        points = [[prng.next_int(size + 1), prng.next_int(size + 1)] for _ in range(4)]
        pairs.append({"case": "random", "points": points})
    return {"plane": square(size), "pairs": pairs}


@generator("geometry/point-in-polygon")
def polygon_and_queries(prng: Prng) -> dict:
    """A polygon of 3 to 8 corners at even coordinates, which may cross itself, and queries at whole ones.

    Half the queries are therefore level with a corner, and some are on the boundary.
    """
    size = [4, 8, 12][prng.next_int(3)]
    half = size // 2
    polygon = []
    for _ in range(3 + prng.next_int(6)):
        polygon.append([2 * prng.next_int(half + 1), 2 * prng.next_int(half + 1)])
    queries = [[prng.next_int(size + 1), prng.next_int(size + 1)] for _ in range(1 + prng.next_int(5))]
    return {"plane": square(size), "polygon": polygon, "queries": queries}
