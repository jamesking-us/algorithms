"""Random inputs for the raster and clipping topics of computational geometry."""

from algoviz import Prng

from . import generator


def square(size: int) -> dict:
    return {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size}


def coordinate(prng: Prng, size: int, halves: bool) -> float | int:
    """A whole number in 0..size, or with `halves` a multiple of one half."""
    return prng.next_int(2 * size + 1) / 2 if halves else prng.next_int(size + 1)


@generator("geometry/bresenham-line")
def raster_lines(prng: Prng) -> dict:
    """1 to 4 lines on a screen up to 16 by 12: any direction, often horizontal, vertical, diagonal or a single pixel."""
    width, height = 1 + prng.next_int(16), 1 + prng.next_int(12)
    lines = []
    for _ in range(1 + prng.next_int(4)):
        x0, y0 = prng.next_int(width), prng.next_int(height)
        x1, y1 = prng.next_int(width), prng.next_int(height)
        kind = prng.next_int(6)
        if kind == 0:
            y1 = y0  # horizontal
        elif kind == 1:
            x1 = x0  # vertical, or a single pixel
        elif kind == 2:
            step = min(abs(x1 - x0), abs(y1 - y0))  # diagonal
            x1 = x0 + step if x1 >= x0 else x0 - step
            y1 = y0 + step if y1 >= y0 else y0 - step
        lines.append([x0, y0, x1, y1])
    return {"width": width, "height": height, "lines": lines}


@generator("geometry/midpoint-circle")
def raster_circles(prng: Prng) -> dict:
    """1 to 3 circles of radius 0 to 9 whose centres may lie off a screen of 1 to 15 pixels square."""
    size = 1 + prng.next_int(15)
    circles = [
        [prng.next_int(size + 6) - 3, prng.next_int(size + 6) - 3, prng.next_int(10)]
        for _ in range(1 + prng.next_int(3))
    ]
    return {"size": size, "circles": circles}


@generator("geometry/cohen-sutherland-clipping")
def segments_and_window(prng: Prng) -> dict:
    """1 to 4 segments, some of a single point, around a window on a small grid; one time in four on halves."""
    size = [4, 8, 20][prng.next_int(3)]
    halves = prng.next_int(4) == 0
    x_min = prng.next_int(size)
    x_max = x_min + 1 + prng.next_int(size - x_min)
    y_min = prng.next_int(size)
    y_max = y_min + 1 + prng.next_int(size - y_min)
    segments = []
    for _ in range(1 + prng.next_int(4)):
        x0, y0 = coordinate(prng, size, halves), coordinate(prng, size, halves)
        if prng.next_int(8) == 0:
            x1, y1 = x0, y0
        else:
            x1, y1 = coordinate(prng, size, halves), coordinate(prng, size, halves)
        segments.append([x0, y0, x1, y1])
    return {"plane": square(size), "window": [x_min, y_min, x_max, y_max], "segments": segments}


def convex_hull(points: list[list[int]]) -> list[list[int]]:
    """Andrew's monotone chain, counter-clockwise, with collinear points left out."""
    points = sorted(set(map(tuple, points)))
    if len(points) < 3:
        return [list(p) for p in points]

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

    lower: list = []
    for p in points:
        while len(lower) >= 2 and cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    upper: list = []
    for p in reversed(points):
        while len(upper) >= 2 and cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return [list(p) for p in lower[:-1] + upper[:-1]]


@generator("geometry/sutherland-hodgman-clipping")
def polygon_and_window(prng: Prng) -> dict:
    """A convex window (the hull of random points, or a rectangle) and a polygon of 3 to 8 corners that may cross itself."""
    size = [6, 12, 20][prng.next_int(3)]
    window = convex_hull(
        [[prng.next_int(size + 1), prng.next_int(size + 1)] for _ in range(3 + prng.next_int(6))]
    )
    if len(window) < 3:
        window = [[1, 1], [size - 1, 1], [size - 1, size - 1], [1, size - 1]]
    halves = prng.next_int(4) == 0
    polygon = [
        [coordinate(prng, size, halves), coordinate(prng, size, halves)] for _ in range(3 + prng.next_int(6))
    ]
    return {"plane": square(size), "window": window, "polygon": polygon}


@generator("geometry/scanline-fill")
def raster_polygon(prng: Prng) -> dict:
    """A polygon of 3 to 8 corners on a screen up to 14 by 12, which may cross itself or have horizontal edges."""
    width, height = 2 + prng.next_int(13), 2 + prng.next_int(11)
    polygon = [[prng.next_int(width), prng.next_int(height)] for _ in range(3 + prng.next_int(6))]
    if all(y == polygon[0][1] for _, y in polygon):
        polygon[0][1] = (polygon[0][1] + 1) % height  # at least two rows
    return {"width": width, "height": height, "polygon": polygon}


@generator("geometry/de-casteljau")
def control_points(prng: Prng) -> dict:
    """2 to 6 control points, whole numbers or quarters, traced in 1 to 8 steps."""
    size = [4, 20][prng.next_int(2)]
    quarters = prng.next_int(3) == 0
    points = []
    for _ in range(2 + prng.next_int(5)):
        x, y = prng.next_int(4 * size + 1), prng.next_int(4 * size + 1)
        points.append([x / 4, y / 4] if quarters else [x // 4, y // 4])
    return {"plane": square(size), "points": points, "steps": 1 + prng.next_int(8)}
