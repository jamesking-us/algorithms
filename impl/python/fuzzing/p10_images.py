from algoviz import Prng

from . import generator

WORDS = [
    "a", "an", "the", "sky", "was", "blue", "and", "so", "still", "quiet", "in", "town", "we", "all", "go",
    "out", "at", "night", "when", "stars", "shine", "over", "hills", "rivers", "long", "road", "home",
]  # fmt: skip


@generator("mathematics/svd-compression")
def svd_image(prng: Prng) -> dict:
    """A grey image of 2 to 12 rows and columns: random, or a sum of one to three products of row and
    column patterns (nearly low rank), never all black."""
    height, width = 2 + prng.next_int(11), 2 + prng.next_int(11)
    seed, ranks = prng.next_int(1000), 1 + prng.next_int(8)
    if prng.next_int(3) == 0:
        return {"seed": seed, "ranks": ranks, "levels": 2 + prng.next_int(9), "width": width, "height": height}
    image = [[0] * width for _ in range(height)]
    for _ in range(1 + prng.next_int(3)):
        rows = [prng.next_int(4) for _ in range(height)]
        cols = [prng.next_int(4) for _ in range(width)]
        for r in range(height):
            for c in range(width):
                image[r][c] = min(9, image[r][c] + rows[r] * cols[c])
    image[prng.next_int(height)][prng.next_int(width)] = 1 + prng.next_int(9)
    return {"seed": seed, "ranks": ranks, "image": image}


@generator("dynamic-programming/knuth-plass")
def paragraph(prng: Prng) -> dict:
    """Two to fourteen short words and a line width at least as long as the longest of them."""
    words = [WORDS[prng.next_int(len(WORDS))] for _ in range(2 + prng.next_int(13))]
    longest = max(len(word) for word in words)
    return {"text": " ".join(words), "width": longest + prng.next_int(14)}


@generator("dynamic-programming/seam-carving")
def carving_image(prng: Prng) -> dict:
    """An image of 2 to 7 rows and 3 to 10 columns of grey levels 1 to 9, and one to three seams to remove."""
    height, width = 2 + prng.next_int(6), 3 + prng.next_int(8)
    levels = 1 + prng.next_int(9)
    image = [[1 + prng.next_int(levels) for _ in range(width)] for _ in range(height)]
    return {"seams": 1 + prng.next_int(min(3, width - 2)), "image": image}


@generator("geometry/edge-detection")
def edge_image(prng: Prng) -> dict:
    """A dark image of 6 to 24 by 5 to 16 pixels with one to three bright rectangles or triangles, sometimes noisy."""
    width, height = 6 + prng.next_int(19), 5 + prng.next_int(12)
    image = [[1] * width for _ in range(height)]
    for _ in range(1 + prng.next_int(3)):
        top, left = prng.next_int(height), prng.next_int(width)
        bottom, right = top + prng.next_int(height - top), left + prng.next_int(width - left)
        shade = 4 + prng.next_int(6)
        triangle = prng.next_int(2) == 0
        for r in range(top, bottom + 1):
            for c in range(left, right + 1):
                if not triangle or c - left <= r - top:
                    image[r][c] = shade
    data = {"image": image, "low": 2 + prng.next_int(4), "high": 6 + prng.next_int(8), "lines": 1 + prng.next_int(4),
            "votes": 2 + prng.next_int(5)}  # fmt: skip
    if prng.next_int(3) == 0:
        data["noise"] = 1 + prng.next_int(2)
        data["seed"] = prng.next_int(1000)
    return data


@generator("geometry/floyd-steinberg-dithering")
def dither_image(prng: Prng) -> dict:
    """An image of 2 to 7 rows and 2 to 12 columns of grey levels 0 to 9."""
    height, width = 2 + prng.next_int(6), 2 + prng.next_int(11)
    if prng.next_int(2) == 0:  # a ramp
        image = [[c * 9 // max(1, width - 1) for c in range(width)] for _ in range(height)]
    else:
        image = [[prng.next_int(10) for _ in range(width)] for _ in range(height)]
    return {"levels": 9, "image": image}


def convex_polygon(prng: Prng, cx: int, cy: int) -> list[list[int]]:
    """The convex hull, counterclockwise, of three to seven random points within 5 of (cx, cy)."""
    while True:
        points = sorted({(cx + prng.next_int(11) - 5, cy + prng.next_int(11) - 5) for _ in range(3 + prng.next_int(5))})
        if len(points) < 3:
            continue

        def turn(o, a, b):
            return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

        lower, upper = [], []
        for p in points:
            while len(lower) >= 2 and turn(lower[-2], lower[-1], p) <= 0:
                lower.pop()
            lower.append(p)
        for p in reversed(points):
            while len(upper) >= 2 and turn(upper[-2], upper[-1], p) <= 0:
                upper.pop()
            upper.append(p)
        hull = lower[:-1] + upper[:-1]
        if len(hull) >= 3:
            return [[x, y] for x, y in hull]


@generator("geometry/collision-detection")
def polygon_pair(prng: Prng) -> dict:
    """Two convex polygons whose centres are up to 8 apart, so that they often overlap, touch or nearly do."""
    a = convex_polygon(prng, prng.next_int(5) - 2, prng.next_int(5) - 2)
    b = convex_polygon(prng, prng.next_int(17) - 8, prng.next_int(17) - 8)
    return {"a": a, "b": b}


@generator("graphs/flow-field-pathfinding")
def crowd_map(prng: Prng) -> dict:
    """A map of 3 to 8 rows and 4 to 10 columns, about a fifth walls, with a goal and one to six agents."""
    rows, cols = 3 + prng.next_int(6), 4 + prng.next_int(7)
    cells = [["#" if prng.next_int(5) == 0 else "." for _ in range(cols)] for _ in range(rows)]
    free = [(r, c) for r in range(rows) for c in range(cols)]
    prng.shuffle(free)
    count = 1 + prng.next_int(min(6, len(free) - 1))
    for k, (r, c) in enumerate(free[: count + 1]):
        cells[r][c] = "G" if k == 0 else "ABCDEF"[k - 1]
    return {"map": ["".join(row) for row in cells]}
