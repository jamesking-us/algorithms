from algoviz import Prng

from . import generator

SQUARE = {"x_min": -3, "x_max": 3, "y_min": -3, "y_max": 3}


def coordinate(prng: Prng, coarse: bool) -> float:
    """A value in [-3, 3]: a whole number when `coarse`, so that repeated values and equal distances turn up."""
    if coarse:
        return float(prng.next_int(7) - 3)
    return (prng.next_int(61) - 30) / 10


def random_points(prng: Prng, count: int) -> list[list[float]]:
    coarse = prng.next_int(2) == 0
    return [[coordinate(prng, coarse), coordinate(prng, coarse)] for _ in range(count)]


@generator("machine-learning/decision-tree")
def labelled_points_and_depth(prng: Prng) -> dict:
    """Random labels on a lattice: repeated positions with different classes, ties between splits, and depth limits that bite."""
    classes = 1 + prng.next_int(3)
    points = [[x, y, prng.next_int(classes)] for x, y in random_points(prng, 1 + prng.next_int(12))]
    coarse = prng.next_int(2) == 0
    return {
        "plane": SQUARE,
        "points": points,
        "max_depth": prng.next_int(5),
        "queries": [[coordinate(prng, coarse), coordinate(prng, coarse)] for _ in range(prng.next_int(3))],
    }


@generator("machine-learning/naive-bayes")
def examples_and_queries(prng: Prng) -> dict:
    """Few examples of many combinations: zero counts are common, with and without smoothing, and so are empty classes."""
    features = []
    for f in range(1 + prng.next_int(3)):
        features.append({"name": "f" + str(f), "values": [chr(ord("a") + f) + str(v) for v in range(2 + prng.next_int(2))]})
    classes = ["c" + str(c) for c in range(2 + prng.next_int(2))]

    def example() -> list[str]:
        return [feature["values"][prng.next_int(len(feature["values"]))] for feature in features]

    examples = [example() + [classes[prng.next_int(len(classes))]] for _ in range(prng.next_int(9))]
    return {
        "features": features,
        "classes": classes,
        "examples": examples,
        "queries": [example() for _ in range(1 + prng.next_int(3))],
        "smoothing": prng.next_int(3),
    }


@generator("machine-learning/principal-component-analysis")
def points_and_start(prng: Prng) -> dict:
    """From one point (no variance at all) to ten, from any starting direction, with limits that cut the iteration short."""
    points = random_points(prng, 1 + prng.next_int(10))
    if prng.next_int(5) == 0:
        points = [[x, points[0][1]] for x, _ in points]  # every point on one horizontal line
    start = [prng.next_int(7) - 3, prng.next_int(7) - 3]
    if start == [0, 0]:
        start = [1, 0]
    return {
        "plane": SQUARE,
        "points": points,
        "start": start,
        "max_iterations": prng.next_int(13),
        "tolerance": [0.1, 0.001][prng.next_int(2)],
    }


def table(values: list[list[int]]) -> dict:
    """A grid in the standard shape, with its rows and columns numbered."""
    return {
        "values": values,
        "row_labels": [str(r) for r in range(len(values))],
        "col_labels": [str(c) for c in range(len(values[0]))],
    }


@generator("machine-learning/convolution")
def image_and_kernel(prng: Prng) -> dict:
    """Kernels from 1×1 to 3×3 on small images, with strides that skip the last columns and padding wider than the kernel needs."""
    size = 1 + prng.next_int(3)
    padding = prng.next_int(3)
    rows = max(1, size - 2 * padding) + prng.next_int(5)
    cols = max(1, size - 2 * padding) + prng.next_int(5)
    image = [[prng.next_int(19) - 9 for _ in range(cols)] for _ in range(rows)]
    kernel = [[prng.next_int(7) - 3 for _ in range(size)] for _ in range(size)]
    return {
        "image": table(image),
        "kernel": table(kernel),
        "stride": 1 + prng.next_int(3),
        "padding": padding,
        "shown": prng.next_int(4),
    }


@generator("machine-learning/dbscan")
def points_and_radius(prng: Prng) -> dict:
    """Lattice points, so many distances equal the radius exactly; radii from too small to all-embracing."""
    return {
        "plane": SQUARE,
        "points": random_points(prng, 1 + prng.next_int(14)),
        "eps": [0.5, 1.0, 1.5, 2.5][prng.next_int(4)],
        "min_points": 1 + prng.next_int(5),
    }
