"""A point-region (bucket) quadtree: squares that split into four when they hold too many points, and a range search that skips squares."""

from algoviz import TracedPlane, Tracer


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


class Square:
    """A square of the plane: x <= px < x + size and y <= py < y + size.

    A leaf holds up to `capacity` points. A square that has split holds none itself: its
    four children, south-west, south-east, north-west and north-east, cover it exactly.
    """

    def __init__(self, number: int, x: int, y: int, size: int, depth: int) -> None:
        self.number = number
        self.x = x
        self.y = y
        self.size = size
        self.depth = depth
        self.points: list[int] = []
        self.children: list[Square] = []

    def corners(self) -> list[tuple[int, int]]:
        return [(self.x, self.y), (self.x + self.size, self.y),
                (self.x + self.size, self.y + self.size), (self.x, self.y + self.size)]


class Quadtree:
    def __init__(self, t: Tracer, plane: TracedPlane, xs: list[int], ys: list[int], size: int, capacity: int) -> None:
        self.t = t
        self.plane = plane
        self.xs = xs
        self.ys = ys
        self.capacity = capacity
        self.squares: list[Square] = []
        self.deepest = 0
        self.root = self.new_square(0, 0, size, 0)

    def new_square(self, x: int, y: int, size: int, depth: int) -> Square:
        square = Square(len(self.squares), x, y, size, depth)
        self.squares.append(square)
        self.draw(square, None)
        return square

    def draw(self, square: Square, state: str | None) -> None:
        self.plane.path(f"square {square.number}", square.corners(), closed=True, state=state)

    def quadrant(self, square: Square, p: int) -> int:
        """Which child holds the point: 0 south-west, 1 south-east, 2 north-west, 3 north-east."""
        half = square.size // 2
        east = 1 if self.xs[p] >= square.x + half else 0
        north = 2 if self.ys[p] >= square.y + half else 0
        return east + north

    # -- inserting -----------------------------------------------------------------

    def insert(self, p: int) -> None:
        """Walk down to the leaf whose square holds the point; split it while it is full."""
        square = self.root
        while square.children:
            square = square.children[self.quadrant(square, p)]
        self.draw(square, "active")
        while len(square.points) == self.capacity:
            self.split(square)
            self.draw(square, None)
            square = square.children[self.quadrant(square, p)]
            self.draw(square, "active")
        square.points.append(p)
        self.plane.mark(p, "done")
        self.draw(square, None)

    def split(self, square: Square) -> None:
        """Give a full square four children and hand its points down to them."""
        half = square.size // 2
        self.t.note(f"The square at ({square.x}, {square.y}) is full: split it into four of side {half}")
        for k in range(4):
            x = square.x + half * (k % 2)
            y = square.y + half * (k // 2)
            square.children.append(self.new_square(x, y, half, square.depth + 1))
        for q in square.points:
            square.children[self.quadrant(square, q)].points.append(q)
        square.points = []
        self.deepest = max(self.deepest, square.depth + 1)
        self.t.set("squares", len(self.squares))
        self.t.set("depth", self.deepest)

    # -- range search --------------------------------------------------------------

    def search(self, box: tuple[int, int, int, int]) -> list[int]:
        """Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included."""
        found: list[int] = []
        self.looked = 0
        self._search(self.root, box, found)
        return found

    def _search(self, square: Square, box: tuple[int, int, int, int], found: list[int]) -> None:
        x_lo, y_lo, x_hi, y_hi = box
        overlaps = (square.x <= x_hi and x_lo < square.x + square.size
                    and square.y <= y_hi and y_lo < square.y + square.size)
        if not overlaps:
            # Nothing in this square can be in the rectangle: skip it and everything under it.
            self.draw(square, "rejected")
            skipped: list[int] = []
            self.collect(square, skipped)
            if skipped:
                self.plane.mark_all(skipped, "rejected")
            return
        self.draw(square, "active")
        for p in square.points:
            self.looked += 1
            self.t.set("points tested", self.looked)
            if x_lo <= self.xs[p] <= x_hi and y_lo <= self.ys[p] <= y_hi:
                found.append(p)
                self.plane.mark(p, "path")
                self.t.set("found", len(found))
            else:
                self.plane.mark(p, "visited")
        for child in square.children:
            self._search(child, box, found)

    def collect(self, square: Square, out: list[int]) -> None:
        """The points in a square, untraced."""
        out.extend(square.points)
        for child in square.children:
            self.collect(child, out)


def run(input: dict, t: Tracer) -> None:
    size = input["size"]
    plane = t.plane("plane", {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size})
    xs = [p[0] for p in input["points"]]
    ys = [p[1] for p in input["points"]]
    t.set("capacity", input["capacity"])
    tree = Quadtree(t, plane, xs, ys, size, input["capacity"])
    for i in range(len(xs)):
        p = plane.add(xs[i], ys[i], name(i))
        tree.insert(p)
    if "range" in input:
        box = tuple(input["range"])
        plane.mark_all(list(range(len(xs))), "idle")
        plane.path("range", [(box[0], box[1]), (box[2], box[1]), (box[2], box[3]), (box[0], box[3])],
                   closed=True, state="target")
        tree.search(box)
