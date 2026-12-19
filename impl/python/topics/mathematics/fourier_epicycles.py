"""Fourier epicycles: redraw a closed outline with a chain of rotating circles.

Read the outline's n points as complex numbers z = x + iy and take their discrete Fourier transform by
the direct sum. Coefficient c_k is a circle: its size is the radius, its angle is where the radius
starts, and k is how many times it turns while the outline is traced once (backwards for the upper half
of the k). Joined tip to tail and all turning at once, the n circles pass through every point. Keeping
only the largest few gives the closest outline that so few circles can draw.
"""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

TAU = 6.283185307179586
ROWS = 8  # how many of the largest circles the table lists
TURNS, RADIUS = 0, 1  # its columns


def square_root(value: float) -> float:
    """The square root by Newton's iteration, written out so that all four languages get the same digits.

    Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
    sizes met here. In your own code, call the library's sqrt.
    """
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(60):
        root = (root + value / root) / 2.0
    return root


def two_places(value: float) -> str:
    """A number that is not negative, to two decimal places."""
    hundredths = int(value * 100.0 + 0.5)
    return f"{hundredths // 100}.{hundredths // 10 % 10}{hundredths % 10}"


class Epicycles:
    """The transform of an outline, and the circles it stands for, largest first."""

    def __init__(self, xs: list[float], ys: list[float]) -> None:
        self.xs = xs
        self.ys = ys
        self.n = len(xs)
        self.re: list[float] = []
        self.im: list[float] = []
        self.transform()
        # The circles in order of size. Coefficient 0 does not turn: it is the centre everything hangs from.
        self.order = sorted(range(1, self.n), key=lambda k: (-self.size2(k), k))

    def transform(self) -> None:
        """c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n), for every k."""
        n = self.n
        for k in range(n):
            sum_re = 0.0
            sum_im = 0.0
            for j in range(n):
                angle = TAU * (k * j % n) / n
                c = fmath.cos(angle)
                s = fmath.sin(angle)
                sum_re += self.xs[j] * c + self.ys[j] * s  # (x + iy)(c - is)
                sum_im += self.ys[j] * c - self.xs[j] * s
            self.re.append(sum_re / n)
            self.im.append(sum_im / n)

    def size2(self, k: int) -> float:
        """The squared radius of circle k."""
        return self.re[k] * self.re[k] + self.im[k] * self.im[k]

    def turns(self, k: int) -> int:
        """How often circle k turns per trip round the outline: the upper half of the k turn backwards."""
        return k if k <= self.n // 2 else k - self.n

    def chain(self, circles: int, step: int, steps: int) -> list[tuple[float, float]]:
        """The joints of the chain of the largest `circles` circles, `step` of `steps` of the way round:
        the centre, then the end of each radius in turn. The last joint is the pen."""
        x = self.re[0]
        y = self.im[0]
        joints = [(x, y)]
        for k in self.order[:circles]:
            turns = self.turns(k)
            angle = TAU * (abs(turns) * step % steps) / steps
            c = fmath.cos(angle)
            s = fmath.sin(angle) if turns >= 0 else -fmath.sin(angle)
            x += self.re[k] * c - self.im[k] * s  # (re + i im)(c + is)
            y += self.re[k] * s + self.im[k] * c
            joints.append((x, y))
        return joints

    def error(self, circles: int) -> float:
        """The root-mean-square distance from the outline's points to where the pen is at their moments."""
        total = 0.0
        for j in range(self.n):
            x, y = self.chain(circles, j, self.n)[-1]
            total += (x - self.xs[j]) * (x - self.xs[j]) + (y - self.ys[j]) * (y - self.ys[j])
        return square_root(total / self.n)


def outside(xs: list[float], ys: list[float], x: float, y: float) -> float:
    """How far (x, y) lies outside the smallest upright box round the outline; 0 if it is inside."""
    over = 0.0
    for gap in (min(xs) - x, x - max(xs), min(ys) - y, y - max(ys)):
        if gap > over:
            over = gap
    return over


def draw(epicycles: Epicycles, circles: int, steps: int, arm_every: int, plane: TracedPlane) -> float:
    """Turn the chain once, drawing it every few steps and the pen's path at every step.
    Returns how far the pen strays outside the outline's box."""
    plane.path("pen", [], state="path")
    strayed = 0.0
    for step in range(steps + 1):
        joints = epicycles.chain(circles, step % steps, steps)
        if step % arm_every == 0:
            plane.path("chain", joints, state="active")
        x, y = joints[-1]
        plane.extend("pen", x, y)
        over = outside(epicycles.xs, epicycles.ys, x, y)
        if over > strayed:
            strayed = over
    return strayed


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Chain of radii")
    t.legend("path", "Path of the pen")
    t.legend("done", "Circle in use")
    xs = [float(p[0]) for p in input["points"]]
    ys = [float(p[1]) for p in input["points"]]
    plane = t.plane("drawing", input["plane"])
    plane.path("outline", list(zip(xs, ys)), closed=True)
    epicycles = Epicycles(xs, ys)
    rows = min(ROWS, len(xs) - 1)
    table: TracedGrid = t.table("circles", [str(i + 1) for i in range(rows)], ["turns", "radius"])
    chart: TracedPlot = t.plot("error", ["rms error"], "circles", "distance")
    t.set("points", len(xs))
    for i in range(rows):
        k = epicycles.order[i]
        table.set(i, TURNS, epicycles.turns(k))
        radius = square_root(epicycles.size2(k))
        table.set_real(i, RADIUS, int(radius * 100.0 + 0.5) / 100.0)  # to two places
    chart.add("rms error", 0, epicycles.error(0))
    used = 0
    for circles in input["circles"]:
        t.set("circles", circles)
        for i in range(used, min(circles, rows)):
            table.mark(i, TURNS, "done")
        for i in range(min(circles, rows), used):
            table.mark(i, TURNS, "idle")
        used = min(circles, rows)
        strayed = draw(epicycles, circles, input["steps"], input["arm_every"], plane)
        chart.add("rms error", circles, epicycles.error(circles))
        t.set("furthest outside the outline's box", two_places(strayed))
