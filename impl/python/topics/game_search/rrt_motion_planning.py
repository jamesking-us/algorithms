"""RRT motion planning: grow a tree from the start through free space by repeatedly picking a random
point, finding the tree node nearest to it and taking one short step from that node towards the point.
A step that would cross an obstacle is thrown away. When a node lands near the goal, the route is read
back through the parents."""

from algoviz import Prng, TracedPlane, Tracer

Rectangle = list[float]  # x_min, y_min, x_max, y_max


def square_root(x: float) -> float:
    """Newton's method, written out so that every language computes the same digits: start above the
    root and step down until the steps stop getting smaller."""
    if x <= 0.0:
        return 0.0
    root = x if x > 1.0 else 1.0
    while True:
        closer = 0.5 * (root + x / root)
        if closer >= root:
            return root
        root = closer


def crosses(ax: float, ay: float, bx: float, by: float, box: Rectangle) -> bool:
    """Whether the segment from a to b touches a rectangle. The segment is a + s (b - a) for s from 0 to 1;
    each pair of opposite sides admits an interval of s, and the segment touches the rectangle exactly
    when the two intervals and [0, 1] have a point in common."""
    enter, leave = 0.0, 1.0
    for start, delta, low, high in ((ax, bx - ax, box[0], box[2]), (ay, by - ay, box[1], box[3])):
        if delta == 0.0:
            if start < low or start > high:
                return False  # parallel to these sides and outside them
            continue
        first = (low - start) / delta
        second = (high - start) / delta
        if first > second:
            first, second = second, first
        if first > enter:
            enter = first
        if second < leave:
            leave = second
        if enter > leave:
            return False
    return True


def one_place(value: float) -> float:
    """A length rounded to one decimal place, for showing."""
    return int(value * 10.0 + 0.5) / 10.0


class Tree:
    """The tree being grown: every node is a point with a parent, and the start is node 0."""

    def __init__(self, plane: TracedPlane, obstacles: list[Rectangle], start: list[float], goal: list[float],
                 step: float, goal_radius: float, goal_bias: float, prng: Prng, t: Tracer) -> None:
        self.plane = plane
        self.obstacles = obstacles
        self.goal = goal
        self.step = step
        self.goal_radius = goal_radius
        self.goal_bias = goal_bias
        self.prng = prng
        self.t = t
        self.x = [start[0]]
        self.y = [start[1]]
        self.parent = [-1]
        self.samples = 0
        self.blocked = 0
        for k, box in enumerate(obstacles):
            corners = [(box[0], box[1]), (box[2], box[1]), (box[2], box[3]), (box[0], box[3])]
            plane.path(f"obstacle {k + 1}", corners, closed=True, state="visited")
        self.point = [plane.add(start[0], start[1], "start")]  # the plane's number for each node
        plane.mark(self.point[0], "pivot")
        self.goal_point = plane.add(goal[0], goal[1], "goal")
        plane.mark(self.goal_point, "target")
        self.probe = -1  # the plane's number for the sample being shown, once there is one

    def sample(self) -> tuple[float, float]:
        """A random point of the plane, or, with probability `goal_bias`, the goal itself."""
        towards_goal = self.prng.next_double() < self.goal_bias
        if towards_goal:
            return self.goal[0], self.goal[1]
        u = self.prng.next_double()
        v = self.prng.next_double()
        plane = self.plane
        return plane.x_min() + u * (plane.x_max() - plane.x_min()), plane.y_min() + v * (plane.y_max() - plane.y_min())

    def nearest(self, x: float, y: float) -> int:
        """The node closest to a point, by comparing squared distances; the earliest of equals."""
        best = 0
        best_distance = (self.x[0] - x) * (self.x[0] - x) + (self.y[0] - y) * (self.y[0] - y)
        for node in range(1, len(self.x)):
            distance = (self.x[node] - x) * (self.x[node] - x) + (self.y[node] - y) * (self.y[node] - y)
            if distance < best_distance:
                best, best_distance = node, distance
        return best

    def free(self, ax: float, ay: float, bx: float, by: float) -> bool:
        """Whether the straight segment from a to b stays clear of every obstacle."""
        for box in self.obstacles:
            if crosses(ax, ay, bx, by, box):
                return False
        return True

    def extend(self, detailed: bool) -> int:
        """One round: sample, find the nearest node, step towards the sample. Returns the new node, or
        -1 if the step was blocked."""
        plane = self.plane
        self.samples += 1
        sx, sy = self.sample()
        near = self.nearest(sx, sy)
        if detailed:
            if self.probe == -1:
                self.probe = plane.add(sx, sy, "sample", "diamond")
                plane.mark(self.probe, "active")
            else:
                plane.move(self.probe, sx, sy)
            plane.pair(self.probe, self.point[near])
        dx, dy = sx - self.x[near], sy - self.y[near]
        squared = dx * dx + dy * dy
        if squared == 0.0:
            return -1  # the sample is a node already
        nx, ny = sx, sy
        if squared > self.step * self.step:
            scale = self.step / square_root(squared)
            nx, ny = self.x[near] + dx * scale, self.y[near] + dy * scale
        if not self.free(self.x[near], self.y[near], nx, ny):
            self.blocked += 1
            if detailed:
                plane.path("blocked", [(self.x[near], self.y[near]), (nx, ny)], state="frontier")
            return -1
        self.x.append(nx)
        self.y.append(ny)
        self.parent.append(near)
        self.point.append(plane.add(nx, ny))
        node = len(self.x) - 1
        plane.path(f"edge {node}", [(self.x[near], self.y[near]), (nx, ny)], state="tree")
        return node

    def reached(self, node: int) -> bool:
        dx, dy = self.x[node] - self.goal[0], self.y[node] - self.goal[1]
        return dx * dx + dy * dy <= self.goal_radius * self.goal_radius

    def grow(self, max_samples: int, detail: int) -> int:
        """Extend the tree until a node is within reach of the goal. Returns that node, or -1 if the
        samples run out. The first `detail` rounds show the sample and the nearest node."""
        t = self.t
        for _ in range(max_samples):
            detailed = self.samples < detail
            node = self.extend(detailed)
            if detailed:
                t.set("samples", self.samples)
            if node != -1 and self.reached(node):
                return node
            if detailed and self.samples == detail:
                self.hide_sample()
                t.note("Every round is the same. From here on only the nodes that are added are shown")
        return -1

    def hide_sample(self) -> None:
        """Take the sample and the last blocked step off the picture."""
        if self.probe != -1:
            self.plane.remove(self.probe)
            self.probe = -1
            if self.blocked > 0:
                self.plane.path("blocked", [])

    def route(self, node: int) -> list[int]:
        """The nodes from the start to a node, read back through the parents."""
        nodes = []
        while node != -1:
            nodes.append(node)
            node = self.parent[node]
        nodes.reverse()
        return nodes


def plan(input: dict, t: Tracer) -> tuple[Tree, list[int]]:
    """Grow a tree for the input's map and return it with the route found (empty if there is none)."""
    t.legend("visited", "Obstacle")
    t.legend("tree", "Tree")
    t.legend("pivot", "Start")
    t.legend("target", "Goal")
    t.legend("active", "Sample")
    t.legend("frontier", "Blocked step")
    t.legend("path", "Route")
    plane = t.plane("space", input["plane"])
    tree = Tree(plane, input["obstacles"], input["start"], input["goal"], input["step"], input["goal_radius"],
                input["goal_bias"], Prng(input["seed"]), t)
    last = tree.grow(input["max_samples"], input["detail"])
    tree.hide_sample()
    t.set("samples", tree.samples)
    t.set("nodes", len(tree.x))
    t.set("blocked steps", tree.blocked)
    if last == -1:
        t.note(f"No node came within reach of the goal in {tree.samples} samples: "
               "that is no proof that there is no route")
        return tree, []
    nodes = tree.route(last)
    length = 0.0
    for k in range(1, len(nodes)):
        dx, dy = tree.x[nodes[k]] - tree.x[nodes[k - 1]], tree.y[nodes[k]] - tree.y[nodes[k - 1]]
        length += square_root(dx * dx + dy * dy)
    plane.path("route", [(tree.x[node], tree.y[node]) for node in nodes], state="path")
    plane.mark_all([tree.point[node] for node in nodes[1:]], "path")
    t.set("route length", one_place(length))
    t.note(f"A node is within reach of the goal after {tree.samples} samples. "
           f"Its parents lead back to the start: a route of {len(nodes) - 1} steps")
    return tree, nodes


def run(input: dict, t: Tracer) -> None:
    plan(input, t)
