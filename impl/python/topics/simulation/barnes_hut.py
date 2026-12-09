"""Barnes-Hut: a quadtree that knows the mass and centre of mass of every square, and a force computation that
treats a far-away square as one body."""

from algoviz import TracedPlane, Tracer


def name(i: int) -> str:
    """Body names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


class Square:
    """A square of the plane, x <= px < x + size and y <= py < y + size, with the total mass of the bodies in it
    and their mass-weighted coordinate sums (whole numbers, so the tree is exact). A leaf holds at most one body;
    a square that has split holds none itself, and its four children cover it."""

    def __init__(self, number: int, x: int, y: int, size: int) -> None:
        self.number = number
        self.x = x
        self.y = y
        self.size = size
        self.body = -1
        self.mass = 0
        self.mass_x = 0
        self.mass_y = 0
        self.children: list[Square] = []

    def corners(self) -> list[tuple[int, int]]:
        return [(self.x, self.y), (self.x + self.size, self.y),
                (self.x + self.size, self.y + self.size), (self.x, self.y + self.size)]

    def holds(self, px: int, py: int) -> bool:
        return self.x <= px < self.x + self.size and self.y <= py < self.y + self.size


class BarnesHut:
    def __init__(self, t: Tracer, plane: TracedPlane, xs: list[int], ys: list[int], masses: list[int],
                 size: int) -> None:
        self.t = t
        self.plane = plane
        self.xs = xs
        self.ys = ys
        self.masses = masses
        self.squares: list[Square] = []
        self.root = self.new_square(0, 0, size)

    def new_square(self, x: int, y: int, size: int) -> Square:
        square = Square(len(self.squares), x, y, size)
        self.squares.append(square)
        self.draw("square", square, "rejected")
        return square

    def draw(self, kind: str, square: Square, state: str) -> None:
        """Outline a square. The walk outlines the squares it opens or groups afresh, on top of the tree."""
        self.plane.path(f"{kind} {square.number}", square.corners(), closed=True, state=state)

    def quadrant(self, square: Square, b: int) -> int:
        """Which child holds the body: 0 south-west, 1 south-east, 2 north-west, 3 north-east."""
        half = square.size // 2
        east = 1 if self.xs[b] >= square.x + half else 0
        north = 2 if self.ys[b] >= square.y + half else 0
        return east + north

    def add_mass(self, square: Square, b: int) -> None:
        square.mass += self.masses[b]
        square.mass_x += self.masses[b] * self.xs[b]
        square.mass_y += self.masses[b] * self.ys[b]

    # -- building ------------------------------------------------------------------

    def insert(self, b: int) -> None:
        """Walk down from the root, adding the body's mass to every square on the way, to an empty leaf. A leaf
        that already holds a body splits, and both carry on down until they are apart."""
        square = self.root
        while True:
            self.add_mass(square, b)
            if square.children:
                square = square.children[self.quadrant(square, b)]
            elif square.body == -1:
                square.body = b
                return
            else:
                self.split(square)
                square = square.children[self.quadrant(square, b)]

    def split(self, square: Square) -> None:
        half = square.size // 2
        for k in range(4):
            square.children.append(self.new_square(square.x + half * (k % 2), square.y + half * (k // 2), half))
        old = square.body
        square.body = -1
        child = square.children[self.quadrant(square, old)]
        child.body = old
        self.add_mass(child, old)
        self.t.set("squares", len(self.squares))

    # -- the force on one body -----------------------------------------------------

    def force(self, target: int, theta: float, arrow: float) -> tuple[float, float]:
        """The pull on the target: m * (dx, dy) / r^2 from every body, the two-dimensional law of gravity, with a
        far-away square standing in for all its bodies at their centre of mass."""
        self.target = target
        self.theta = theta
        self.arrow = arrow
        self.ax = 0.0
        self.ay = 0.0
        self.interactions = 0
        self.visit(self.root)
        return self.ax, self.ay

    def visit(self, square: Square) -> None:
        if square.mass == 0 or square.body == self.target:
            return  # an empty square pulls nothing, and the target does not pull itself
        tx = self.xs[self.target]
        ty = self.ys[self.target]
        if square.body >= 0:
            b = square.body
            self.pull(self.masses[b], float(self.xs[b] - tx), float(self.ys[b] - ty))
            self.plane.mark(b, "visited")
            self.trace_pull()
            return
        cx = square.mass_x / square.mass
        cy = square.mass_y / square.mass
        dx = cx - tx
        dy = cy - ty
        d2 = dx * dx + dy * dy
        side = float(square.size)
        # Far enough when side / distance < theta; squared, so no square root is needed. A square that holds the
        # target is always opened: its centre of mass includes the target itself.
        if not square.holds(tx, ty) and side * side < self.theta * self.theta * d2:
            self.pull(square.mass, dx, dy)
            self.draw("group", square, "done")
            inside: list[int] = []
            self.collect(square, inside)
            self.plane.mark_all(inside, "tree")
            centre = self.plane.add(cx, cy, None, "diamond")
            self.plane.mark(centre, "done")
            self.trace_pull()
            return
        self.draw("opened", square, "frontier")
        for child in square.children:
            self.visit(child)

    def pull(self, mass: int, dx: float, dy: float) -> None:
        d2 = dx * dx + dy * dy
        self.ax += mass * dx / d2
        self.ay += mass * dy / d2
        self.interactions += 1

    def trace_pull(self) -> None:
        tx = self.xs[self.target]
        ty = self.ys[self.target]
        self.plane.path("force", [(tx, ty), (tx + self.arrow * self.ax, ty + self.arrow * self.ay)], state="path")
        self.t.set("interactions", self.interactions)

    def collect(self, square: Square, out: list[int]) -> None:
        """The bodies in a square, untraced, in tree order."""
        if square.body >= 0:
            out.append(square.body)
        for child in square.children:
            self.collect(child, out)


def run(input: dict, t: Tracer) -> None:
    size = input["size"]
    plane = t.plane("plane", {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size})
    t.legend("active", "Target")
    t.legend("visited", "Pulls directly")
    t.legend("tree", "Pulls as a group")
    t.legend("frontier", "Opened")
    t.legend("done", "Centre of mass")
    xs = [b[0] for b in input["bodies"]]
    ys = [b[1] for b in input["bodies"]]
    masses = [b[2] for b in input["bodies"]]
    target = input["target"]
    theta = input["theta"]
    t.set("theta", theta)
    tree = BarnesHut(t, plane, xs, ys, masses, size)
    for b in range(len(xs)):
        # past 26 bodies the labels would crowd the picture
        plane.add(xs[b], ys[b], f"{name(b)} ({masses[b]})" if len(xs) <= 26 else None)
        tree.insert(b)
    plane.mark(target, "active")
    t.set("direct sum", len(xs) - 1)
    ex = 0.0
    ey = 0.0
    for b in range(len(xs)):  # the exact sum over every other body, for comparison
        if b != target:
            dx = float(xs[b] - xs[target])
            dy = float(ys[b] - ys[target])
            d2 = dx * dx + dy * dy
            ex += masses[b] * dx / d2
            ey += masses[b] * dy / d2
    arrow = input["arrow"]
    plane.path("exact", [(xs[target], ys[target]), (xs[target] + arrow * ex, ys[target] + arrow * ey)],
               state="pivot")
    t.set("exact x", ex)
    t.set("exact y", ey)
    t.set("interactions", 0)
    ax, ay = tree.force(target, theta, arrow)
    t.set("force x", ax)
    t.set("force y", ay)
