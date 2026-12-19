"""Ray tracing with a bounding-volume hierarchy, in two dimensions.

A ray is cast from the eye through each point of a screen, and the question is always the same: which
shape does it hit first? Testing every shape for every ray is too slow. The hierarchy wraps the shapes
in boxes, and boxes in bigger boxes: a ray that misses a box cannot hit anything inside it, so one
cheap test rules out the whole subtree. The shapes here are circles and the boxes are upright
rectangles.
"""

from algoviz import TracedNode, TracedPlane, Tracer, fmath

TAU = 6.283185307179586
SIDES = 16  # a circle is drawn as a polygon of this many sides
FAR = 1.0e30  # further than any ray travels


def square_root(value: float) -> float:
    """The square root by Newton's iteration, written out so that all four languages get the same digits.
    In your own code, call the library's sqrt."""
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(60):
        root = (root + value / root) / 2.0
    return root


def enters_box(box: list[float], ox: float, oy: float, dx: float, dy: float) -> float:
    """How far along the ray from (ox, oy) in direction (dx, dy) it enters the box [x0, y0, x1, y1], in units
    of the direction's length; -1 if it misses. The slab test: the ray is inside the box while it is between
    the two vertical sides and between the two horizontal sides at once."""
    near = 0.0
    far = FAR
    for low, high, o, d in ((box[0], box[2], ox, dx), (box[1], box[3], oy, dy)):
        if d == 0.0:
            if o < low or o > high:
                return -1.0
        else:
            first = (low - o) / d
            second = (high - o) / d
            if first > second:
                first, second = second, first
            if first > near:
                near = first
            if second < far:
                far = second
        if near > far:
            return -1.0
    return near


def hits_circle(circle: list[float], ox: float, oy: float, dx: float, dy: float) -> float:
    """How far along the ray it first meets the circle [cx, cy, r]; -1 if it never does. The points of the
    ray at distance t are on the circle where a quadratic in t is zero."""
    fx = ox - circle[0]
    fy = oy - circle[1]
    a = dx * dx + dy * dy
    b = 2.0 * (fx * dx + fy * dy)
    c = fx * fx + fy * fy - circle[2] * circle[2]
    discriminant = b * b - 4.0 * a * c
    if discriminant < 0.0:
        return -1.0
    root = square_root(discriminant)
    t = (-b - root) / (2.0 * a)
    if t < 0.0:
        t = (-b + root) / (2.0 * a)  # the eye is inside the circle
    return t if t >= 0.0 else -1.0


class Hierarchy:
    """A binary tree of boxes over the circles. Every leaf holds one circle."""

    def __init__(self, circles: list[list[float]], split: str, plane: TracedPlane, t: Tracer) -> None:
        self.circles = circles
        self.split = split
        self.plane = plane
        self.t = t
        self.nodes = t.nodes("hierarchy", "tree")
        self.box: list[list[float]] = []  # by node number
        self.leaf: list[int] = []  # the circle in a leaf; -1 for an inner node
        self.handle: list[TracedNode] = []
        self.box_tests = 0
        self.circle_tests = 0
        self.depth = 0  # boxes on the longest way down
        self.root = self.build(list(range(len(circles))), 1)

    def bounds(self, members: list[int]) -> list[float]:
        """The smallest upright box round the given circles."""
        box = [FAR, FAR, -FAR, -FAR]
        for i in members:
            cx, cy, r = self.circles[i]
            box = [min(box[0], cx - r), min(box[1], cy - r), max(box[2], cx + r), max(box[3], cy + r)]
        return box

    def draw_box(self, node: TracedNode, state: str) -> None:
        x0, y0, x1, y1 = self.box[node.id]
        self.plane.path(f"box {node.id}", [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], closed=True, state=state)

    def build(self, members: list[int], level: int) -> TracedNode:
        """Box the given circles, then split them in two along the axis their centres spread furthest on."""
        if level > self.depth:
            self.depth = level
        if len(members) == 1:
            node = self.nodes.create(members[0], f"c{members[0]}")
        else:
            node = self.nodes.create(len(members), str(len(members)))
        self.handle.append(node)
        self.box.append(self.bounds(members))
        self.leaf.append(members[0] if len(members) == 1 else -1)
        self.draw_box(node, "frontier")
        if len(members) > 1:
            xs = [self.circles[i][0] for i in members]
            ys = [self.circles[i][1] for i in members]
            axis = 0 if max(xs) - min(xs) >= max(ys) - min(ys) else 1
            ordered = sorted(members, key=lambda i: (self.circles[i][axis], i))
            cut = len(ordered) // 2  # the median: half the circles on each side
            if self.split == "midpoint":  # cut space in half instead, whatever that does to the counts
                low = self.circles[ordered[0]][axis]
                high = self.circles[ordered[-1]][axis]
                middle = (low + high) / 2.0
                below = sum(1 for i in ordered if self.circles[i][axis] < middle)
                if 0 < below < len(ordered):
                    cut = below
            left = self.build(ordered[:cut], level + 1)
            right = self.build(ordered[cut:], level + 1)
            node.set_children([left, right])
        return node

    def trace(self, ox: float, oy: float, dx: float, dy: float, follow: bool) -> tuple[int, float]:
        """The first circle the ray hits and how far along, or (-1, -1). With `follow`, every test is shown."""
        best = -1
        best_t = -1.0
        stack = [self.root]
        marked = []
        told = False
        while stack:
            node = stack.pop()
            self.box_tests += 1
            entry = enters_box(self.box[node.id], ox, oy, dx, dy)
            skip = entry < 0.0 or (best >= 0 and entry > best_t)
            if follow:
                marked.append(node)
                self.nodes.pointer("testing", node)
                if skip:
                    node.mark("target")
                    self.draw_box(node, "target")
                    if entry >= 0.0 and not told:
                        told = True
                        self.t.note(f"The ray enters this box only after its hit on circle {best}: nothing inside can be nearer")
                else:
                    node.mark("visited")
                    self.draw_box(node, "visited")
            if skip:
                continue
            circle = self.leaf[node.id]
            if circle >= 0:
                self.circle_tests += 1
                hit = hits_circle(self.circles[circle], ox, oy, dx, dy)
                if hit >= 0.0 and (best < 0 or hit < best_t):
                    best = circle
                    best_t = hit
                    if follow:
                        node.mark("done")
                continue
            left, right = node.children()
            # Look first in the child whose box centre is nearer along the ray: a hit there may rule the other out.
            if self.along(left, ox, oy, dx, dy) <= self.along(right, ox, oy, dx, dy):
                stack.append(right)
                stack.append(left)
            else:
                stack.append(left)
                stack.append(right)
        if follow:
            self.nodes.drop("testing")
            self.t.set("boxes tested for the followed ray", len(marked))
            for node in marked:
                node.mark("idle")
                self.draw_box(node, "frontier")
        return best, best_t

    def along(self, node: TracedNode, ox: float, oy: float, dx: float, dy: float) -> float:
        """How far along the ray's direction the centre of the node's box lies."""
        x0, y0, x1, y1 = self.box[node.id]
        return ((x0 + x1) / 2.0 - ox) * dx + ((y0 + y1) / 2.0 - oy) * dy


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Bounding box")
    t.legend("visited", "Box the ray enters")
    t.legend("target", "Box ruled out: subtree skipped")
    t.legend("done", "Circle hit")
    t.legend("path", "Ray")
    circles = [[float(v) for v in circle] for circle in input["circles"]]
    plane = t.plane("scene", input["plane"])
    for i, (cx, cy, r) in enumerate(circles):
        outline = [(cx + r * fmath.cos(TAU * k / SIDES), cy + r * fmath.sin(TAU * k / SIDES)) for k in range(SIDES)]
        plane.path(f"circle {i}", outline, closed=True)
    ox, oy = float(input["eye"][0]), float(input["eye"][1])
    plane.add(ox, oy, "eye", "diamond")
    sx0, sy0 = float(input["screen"][0][0]), float(input["screen"][0][1])
    sx1, sy1 = float(input["screen"][1][0]), float(input["screen"][1][1])
    plane.path("screen", [(sx0, sy0), (sx1, sy1)])
    hierarchy = Hierarchy(circles, input["split"], plane, t)
    t.set("depth of the tree", hierarchy.depth)
    rays = input["rays"]
    world = [float(input["plane"][side]) for side in ("x_min", "y_min", "x_max", "y_max")]
    chart = t.plot("tests", ["with the hierarchy", "one by one"], "ray", "tests")
    followed = input["follow"]
    if followed >= 0:
        dx = sx0 + (sx1 - sx0) * followed / (rays - 1) - ox
        dy = sy0 + (sy1 - sy0) * followed / (rays - 1) - oy
        t.note(f"Follow ray {followed} down the tree: test a box, and go inside only if the ray enters it")
        reach = leaves_at(world, ox, oy, dx, dy)
        plane.path(f"ray {followed}", [(ox, oy), (ox + dx * reach, oy + dy * reach)], state="path")
        hierarchy.trace(ox, oy, dx, dy, True)
        hierarchy.box_tests = 0  # this ray is traced again in its turn
        hierarchy.circle_tests = 0
    for ray in range(rays):  # one ray through each point of the screen
        dx = sx0 + (sx1 - sx0) * ray / (rays - 1) - ox
        dy = sy0 + (sy1 - sy0) * ray / (rays - 1) - oy
        before = hierarchy.box_tests + hierarchy.circle_tests
        circle, distance = hierarchy.trace(ox, oy, dx, dy, False)
        reach = distance if circle >= 0 else leaves_at(world, ox, oy, dx, dy)
        plane.path(f"ray {ray}", [(ox, oy), (ox + dx * reach, oy + dy * reach)], state="path")
        if circle >= 0:
            plane.add(ox + dx * reach, oy + dy * reach)
        chart.add("with the hierarchy", ray, hierarchy.box_tests + hierarchy.circle_tests - before)
        chart.add("one by one", ray, len(circles))
        t.set("box tests", hierarchy.box_tests)
        t.set("circle tests", hierarchy.circle_tests)
        t.set("one by one would test", (ray + 1) * len(circles))


def leaves_at(world: list[float], ox: float, oy: float, dx: float, dy: float) -> float:
    """How far along the ray it leaves the picture, for drawing a ray that hits nothing."""
    far = FAR
    for low, high, o, d in ((world[0], world[2], ox, dx), (world[1], world[3], oy, dy)):
        if d != 0.0:
            first = (low - o) / d
            second = (high - o) / d
            if first > second:
                second = first
            if second < far:
                far = second
    return far if far < FAR else 0.0
