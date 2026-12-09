"""A k-d tree in two dimensions: split at the median on x, then on y, and search by pruning whole cells."""

from algoviz import TracedNode, TracedPlane, Tracer, fmath

X, Y = 0, 1
STEPS = 36  # corners of the polygon drawn for a circle
TURN = 6.283185307179586 / STEPS


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def circle(cx: float, cy: float, px: float, py: float) -> list[tuple[float, float]]:
    """A circle around (cx, cy) through (px, py), as a polygon: no square root is needed."""
    dx = px - cx
    dy = py - cy
    corners = []
    for k in range(STEPS):
        c = fmath.cos(k * TURN)
        s = fmath.sin(k * TURN)
        corners.append((cx + (dx * c - dy * s), cy + (dx * s + dy * c)))
    return corners


class KdTree:
    """Points in a 2-d tree.

    A node at even depth splits its cell with a vertical line through its point and compares
    x; a node at odd depth splits with a horizontal line and compares y. Points on the low
    side of the line (equal coordinates included) are in the left subtree, points on the
    high side in the right subtree.
    """

    def __init__(self, t: Tracer, plane: TracedPlane, xs: list[int], ys: list[int]) -> None:
        self.t = t
        self.plane = plane
        self.xs = xs
        self.ys = ys
        self.nodes = t.nodes("tree", "tree")
        self.root: TracedNode | None = None
        self.point: list[int] = []  # the point each node holds, by node number
        self.axis: list[int] = []  # the coordinate each node compares
        self.line: list[list[tuple[float, float]]] = []  # each node's splitting line, for drawing
        self.measured = 0
        self.pruned = 0

    def coord(self, p: int, axis: int) -> int:
        return self.xs[p] if axis == X else self.ys[p]

    # -- building ------------------------------------------------------------------

    def build(self, points: list[int], box: tuple[int, int, int, int]) -> None:
        """Build the tree over the points. `box` is the plane: x_lo, y_lo, x_hi, y_hi."""
        self.root = self._build(points, 0, box, None, "")
        self.nodes.pointer("root", self.root)

    def _build(self, points: list[int], depth: int, box: tuple[int, int, int, int],
               parent: TracedNode | None, side: str) -> TracedNode | None:
        """Make the subtree for the points in one cell and hang it from `parent` on `side`."""
        if not points:
            return None
        axis = depth % 2
        self.plane.mark_all(points, "frontier")
        # The median in this coordinate; ties are broken by the other coordinate, then by number.
        ordered = sorted(points, key=lambda p: (self.coord(p, axis), self.coord(p, 1 - axis), p))
        middle = len(ordered) // 2
        p = ordered[middle]
        self.plane.mark(p, "pivot")
        x_lo, y_lo, x_hi, y_hi = box
        if axis == X:
            line = [(self.xs[p], y_lo), (self.xs[p], y_hi)]
            low_box, high_box = (x_lo, y_lo, self.xs[p], y_hi), (self.xs[p], y_lo, x_hi, y_hi)
        else:
            line = [(x_lo, self.ys[p]), (x_hi, self.ys[p])]
            low_box, high_box = (x_lo, y_lo, x_hi, self.ys[p]), (x_lo, self.ys[p], x_hi, y_hi)
        self.plane.path("split " + name(p), line)

        node = self.nodes.create(p, name(p))
        node.note("x" if axis == X else "y")
        self.point.append(p)
        self.axis.append(axis)
        self.line.append(line)
        if parent is not None:
            parent.set_child(side, node)
        self.plane.mark(p, "done")

        self._build(ordered[:middle], depth + 1, low_box, node, "left")
        self._build(ordered[middle + 1:], depth + 1, high_box, node, "right")
        return node

    # -- nearest neighbour ---------------------------------------------------------

    def distance2(self, p: int, qx: int, qy: int) -> int:
        dx = self.xs[p] - qx
        dy = self.ys[p] - qy
        return dx * dx + dy * dy

    def nearest(self, q: int, qx: int, qy: int) -> int:
        """The point nearest to (qx, qy), which is point `q` of the plane. Squared distances only."""
        self.best = -1
        self.best_d2 = 0
        self._nearest(self.root, q, qx, qy)
        self.nodes.drop("cur")
        return self.best

    def _nearest(self, node: TracedNode | None, q: int, qx: int, qy: int) -> None:
        if node is None:
            return
        p = self.point[node.id]
        axis = self.axis[node.id]
        self.nodes.pointer("cur", node)
        self.plane.pair(q, p)
        d2 = self.distance2(p, qx, qy)
        self.measured += 1
        self.t.set("measured", self.measured)
        if self.best < 0 or d2 < self.best_d2:
            if self.best >= 0:
                self.plane.mark(self.best, "visited")
            self.best = p
            self.best_d2 = d2
            self.plane.mark(p, "path")
            self.plane.path("best", [(qx, qy), (self.xs[p], self.ys[p])], state="path")
            self.plane.path("reach", circle(qx, qy, self.xs[p], self.ys[p]), closed=True, state="frontier")
            self.t.set("best", name(p))
            self.t.set("best d²", d2)
        else:
            self.plane.mark(p, "visited")
        node.mark("visited")

        # Search the side of the line the query is on first: the best is most likely there.
        gap = (qx if axis == X else qy) - self.coord(p, axis)
        near, far = (node.left, node.right) if gap < 0 else (node.right, node.left)
        self._nearest(near, q, qx, qy)
        if far is None:
            return
        # The far side can only hold a nearer point if the line is nearer than the best so far.
        self.nodes.pointer("cur", node)
        self.plane.path("split " + name(p), self.line[node.id], state="active")
        if gap * gap < self.best_d2:
            self.t.note(f"The line through {name(p)} is {abs(gap)} away: "
                        f"{abs(gap)}² = {gap * gap} < {self.best_d2}, the best d², so a nearer point may lie beyond it")
            self.plane.path("split " + name(p), self.line[node.id])
            self._nearest(far, q, qx, qy)
        else:
            self.t.note(f"The line through {name(p)} is {abs(gap)} away: "
                        f"{abs(gap)}² = {gap * gap} ≥ {self.best_d2}, the best d², so skip everything beyond it")
            self.plane.path("split " + name(p), self.line[node.id])
            self.prune(far)

    # -- range search --------------------------------------------------------------

    def search(self, box: tuple[int, int, int, int]) -> list[int]:
        """Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included."""
        found: list[int] = []
        self._search(self.root, box, found)
        self.nodes.drop("cur")
        return found

    def _search(self, node: TracedNode | None, box: tuple[int, int, int, int], found: list[int]) -> None:
        if node is None:
            return
        p = self.point[node.id]
        axis = self.axis[node.id]
        x_lo, y_lo, x_hi, y_hi = box
        self.nodes.pointer("cur", node)
        self.plane.probe(p)
        self.measured += 1
        self.t.set("measured", self.measured)
        if x_lo <= self.xs[p] <= x_hi and y_lo <= self.ys[p] <= y_hi:
            found.append(p)
            self.plane.mark(p, "path")
            node.mark("path")
            self.t.set("found", len(found))
        else:
            self.plane.mark(p, "visited")
            node.mark("visited")
        # The left subtree is on the low side of the line, the right subtree on the high side.
        c = self.coord(p, axis)
        lo, hi = (x_lo, x_hi) if axis == X else (y_lo, y_hi)
        if lo <= c:
            self._search(node.left, box, found)
        else:
            self.prune(node.left)
        if c <= hi:
            self._search(node.right, box, found)
        else:
            self.prune(node.right)

    # -- shared --------------------------------------------------------------------

    def prune(self, node: TracedNode | None) -> None:
        """Skip a whole subtree: none of its points is looked at."""
        if node is None:
            return
        skipped: list[int] = []
        self.collect(node, skipped)
        self.nodes.pointer("cur", node)
        node.mark("rejected")
        self.plane.mark_all(skipped, "rejected")
        self.pruned += len(skipped)
        self.t.set("skipped", self.pruned)

    def collect(self, node: TracedNode | None, out: list[int]) -> None:
        """The points of a subtree, untraced."""
        if node is None:
            return
        out.append(self.point[node.id])
        self.collect(node.left, out)
        self.collect(node.right, out)


def run(input: dict, t: Tracer) -> None:
    spec = input["plane"]
    plane = t.plane("plane", spec)
    xs = [p[0] for p in input["points"]]
    ys = [p[1] for p in input["points"]]
    points = [plane.add(x, y, name(i)) for i, (x, y) in enumerate(zip(xs, ys))]
    tree = KdTree(t, plane, xs, ys)
    tree.build(points, (spec["x_min"], spec["y_min"], spec["x_max"], spec["y_max"]))
    t.set("points", len(points))

    if "nearest" in input:
        qx, qy = input["nearest"]
        plane.mark_all(points, "idle")
        q = plane.add(qx, qy, "q", "diamond")
        plane.mark(q, "target")
        tree.nearest(q, qx, qy)
    if "range" in input:
        box = tuple(input["range"])
        plane.mark_all(points, "idle")
        plane.path("range", [(box[0], box[1]), (box[2], box[1]), (box[2], box[3]), (box[0], box[3])],
                   closed=True, state="target")
        tree.search(box)
