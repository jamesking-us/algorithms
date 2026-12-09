"""Support vector machine: the line between two classes with the widest margin, found by sequential minimal optimisation."""

from algoviz import TracedGrid, TracedPlane, Tracer

TOLERANCE = 0.001  # stop when no pair of points breaks the optimality conditions by more than this


def line(plane: TracedPlane, w1: float, w2: float, b: float, level: float) -> list[tuple[float, float]]:
    """Two points on the line w1·x + w2·y + b = level, on opposite edges of the plane. None if there is no line."""
    if w1 == 0.0 and w2 == 0.0:
        return []
    if abs(w2) >= abs(w1):  # closer to horizontal: one end on the left edge, one on the right
        return [
            (plane.x_min(), (level - b - w1 * plane.x_min()) / w2),
            (plane.x_max(), (level - b - w1 * plane.x_max()) / w2),
        ]
    return [
        ((level - b - w2 * plane.y_min()) / w1, plane.y_min()),
        ((level - b - w2 * plane.y_max()) / w1, plane.y_max()),
    ]


class Machine:
    """A linear support vector machine trained in its dual form.

    Each point k has a class y_k of +1 or -1 and a multiplier alpha_k between 0 and C, and the
    multipliers always balance: Σ alpha_k·y_k = 0. The line is w·p + b = 0 with
    w = Σ alpha_k·y_k·p_k, so only points with alpha above zero, the support vectors, shape it.
    """

    def __init__(self, plane: TracedPlane, alphas: TracedGrid, t: Tracer, points: list[int], signs: list[int], c: float) -> None:
        self.plane = plane
        self.alphas = alphas
        self.t = t
        self.points = points
        self.signs = signs
        self.c = c
        self.alpha = [0.0] * len(points)
        self.w1 = 0.0
        self.w2 = 0.0
        self.b = 0.0
        self.markers = [-1] * len(points)  # the diamond over each support vector, or -1

    def dot(self, i: int, j: int) -> float:
        """The kernel: here the plain dot product of two points."""
        return self.plane.x(self.points[i]) * self.plane.x(self.points[j]) + self.plane.y(self.points[i]) * self.plane.y(self.points[j])

    def offset(self, k: int) -> float:
        """The b that would put point k exactly on its own margin line: y_k - w·p_k."""
        return self.signs[k] - (self.w1 * self.plane.x(self.points[k]) + self.w2 * self.plane.y(self.points[k]))

    def score(self, k: int) -> float:
        """w·p + b for point k: positive on the +1 side of the line."""
        return self.w1 * self.plane.x(self.points[k]) + self.w2 * self.plane.y(self.points[k]) + self.b

    def can_raise(self, k: int) -> bool:
        """Whether alpha_k·y_k may grow: alpha_k is below C for a +1 point, above 0 for a -1 point."""
        return self.alpha[k] < self.c if self.signs[k] > 0 else self.alpha[k] > 0.0

    def can_lower(self, k: int) -> bool:
        """Whether alpha_k·y_k may shrink."""
        return self.alpha[k] > 0.0 if self.signs[k] > 0 else self.alpha[k] < self.c

    def worst_pair(self) -> tuple[int, int, float, float]:
        """The maximal violating pair: of the points free to move, i asks for the largest b and j for the smallest.

        At the optimum no point that may be raised asks for more than any point that may be
        lowered, and b sits between the two. Returns i, j and what they ask for; -1 if there is none.
        """
        i = -1
        j = -1
        high = 0.0
        low = 0.0
        for k in range(len(self.points)):
            value = self.offset(k)
            if self.can_raise(k) and (i < 0 or value > high):
                i = k
                high = value
            if self.can_lower(k) and (j < 0 or value < low):
                j = k
                low = value
        return i, j, high, low

    def show(self) -> None:
        """Draw the line and the two margin lines, where the score is +1 and -1."""
        self.plane.path("boundary", line(self.plane, self.w1, self.w2, self.b, 0.0), state="path")
        self.plane.path("margin +1", line(self.plane, self.w1, self.w2, self.b, 1.0))
        self.plane.path("margin -1", line(self.plane, self.w1, self.w2, self.b, -1.0))

    def mark_support(self, k: int) -> None:
        """Put a diamond over point k while it is a support vector, and take it away when it stops being one."""
        if self.alpha[k] > 0.0 and self.markers[k] < 0:
            self.markers[k] = self.plane.add(self.plane.x(self.points[k]), self.plane.y(self.points[k]), None, "diamond")
            self.plane.group(self.markers[k], (self.signs[k] + 1) // 2)
        elif self.alpha[k] == 0.0 and self.markers[k] >= 0:
            self.plane.remove(self.markers[k])
            self.markers[k] = -1

    def step(self, i: int, j: int, high: float, low: float) -> None:
        """Move alpha_i and alpha_j together, keeping Σ alpha·y = 0, as far as helps and the limits 0 and C allow."""
        # Along this direction w changes by d·(p_i - p_j), and the objective is a parabola in d.
        curvature = self.dot(i, i) + self.dot(j, j) - 2.0 * self.dot(i, j)
        if curvature <= 0.0:
            curvature = 1e-12  # two points in the same place: the objective is a straight line, so go to a limit
        d = (high - low) / curvature
        room_i = self.c - self.alpha[i] if self.signs[i] > 0 else self.alpha[i]
        room_j = self.alpha[j] if self.signs[j] > 0 else self.c - self.alpha[j]
        d = min(d, room_i, room_j)

        self.alpha[i] = self.alpha[i] + self.signs[i] * d
        self.alpha[j] = self.alpha[j] - self.signs[j] * d
        if d == room_i:
            self.alpha[i] = self.c if self.signs[i] > 0 else 0.0  # land exactly on the limit
        if d == room_j:
            self.alpha[j] = 0.0 if self.signs[j] > 0 else self.c
        self.alphas.set_real(0, i, self.alpha[i])
        self.alphas.set_real(0, j, self.alpha[j])
        self.w1 += d * (self.plane.x(self.points[i]) - self.plane.x(self.points[j]))
        self.w2 += d * (self.plane.y(self.points[i]) - self.plane.y(self.points[j]))

    def train(self, max_steps: int) -> bool:
        """Improve the worst pair until no pair breaks the conditions by more than the tolerance. Whether that happened."""
        for steps in range(max_steps + 1):
            i, j, high, low = self.worst_pair()
            if i >= 0 and j >= 0:
                self.b = (high + low) / 2.0  # b halfway between what the two sides ask for
            if steps > 0:
                self.show()
            if i < 0 or j < 0 or high - low < TOLERANCE:
                return True
            if steps == max_steps:
                return False
            self.t.set("violation", high - low)
            self.plane.pair(self.points[i], self.points[j])
            self.step(i, j, high, low)
            self.mark_support(i)
            self.mark_support(j)
        return False

    def support_vectors(self) -> int:
        return sum(1 for a in self.alpha if a > 0.0)

    def training_errors(self) -> int:
        """Points on the wrong side of the line, or on it."""
        return sum(1 for k in range(len(self.points)) if self.signs[k] * self.score(k) <= 0.0)


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("data", input["plane"])
    points = []
    signs = []
    for x, y, label in input["points"]:
        point = plane.add(float(x), float(y), str(len(points) + 1))
        plane.group(point, label)
        points.append(point)
        signs.append(1 if label == 1 else -1)
    alphas = t.table("alpha", ["alpha"], [str(k + 1) for k in range(len(points))])
    t.set("C", input["c"])

    machine = Machine(plane, alphas, t, points, signs, float(input["c"]))
    if not machine.train(input["max_steps"]):
        t.note(f"Stopped at the limit of {input['max_steps']} steps: some pair still breaks the conditions")
    t.set("violation", None)
    t.set("support vectors", machine.support_vectors())
    t.set("training errors", machine.training_errors())
