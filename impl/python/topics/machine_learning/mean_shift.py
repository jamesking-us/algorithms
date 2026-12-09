"""Mean shift: move a window to the mean of the points inside it until it stops; where it stops is a peak of the density."""

from algoviz import TracedPlane, Tracer, fmath

SIDES = 32


def circle(x: float, y: float, radius: float) -> list[tuple[float, float]]:
    """A polygon of SIDES corners standing in for the window's edge."""
    corners = []
    for k in range(SIDES):
        angle = 2.0 * fmath.PI * k / SIDES
        corners.append((x + radius * fmath.cos(angle), y + radius * fmath.sin(angle)))
    return corners


def density(xs: list[float], ys: list[float], reach: float, x: float, y: float) -> float:
    """The density that a flat window climbs: every point within `reach` adds 1 - (distance / reach)²."""
    total = 0.0
    for i in range(len(xs)):
        dx = x - xs[i]
        dy = y - ys[i]
        closeness = 1.0 - (dx * dx + dy * dy) / (reach * reach)
        if closeness > 0.0:
            total += closeness
    return total


def window_mean(xs: list[float], ys: list[float], reach: float, x: float, y: float) -> tuple[float, float, int]:
    """The mean of the points within `reach` of (x, y), and how many there are. Distances are compared squared."""
    sum_x = 0.0
    sum_y = 0.0
    count = 0
    for i in range(len(xs)):
        dx = xs[i] - x
        dy = ys[i] - y
        if dx * dx + dy * dy <= reach * reach:
            sum_x += xs[i]
            sum_y += ys[i]
            count += 1
    if count == 0:
        return x, y, 0
    return sum_x / count, sum_y / count, count


def mean_shift(plane: TracedPlane, t: Tracer, points: list[int], reach: float, max_steps: int) -> list[int]:
    """Climb from every point in turn. Return the number of the peak each point climbs to."""
    xs = [plane.x(p) for p in points]
    ys = [plane.y(p) for p in points]
    peaks: list[int] = []
    assignment = []
    for i in range(len(points)):
        plane.mark(points[i], "active")
        x = xs[i]
        y = ys[i]
        climber = plane.add(x, y, None, "diamond")
        plane.path("window", circle(x, y, reach), closed=True, state="active")
        plane.path("climb", [(x, y)], state="path")
        for step in range(1, max_steps + 1):
            next_x, next_y, count = window_mean(xs, ys, reach, x, y)
            t.set("in window", count)
            if next_x == x and next_y == y:
                break  # the window is already centred on the mean of what it holds: a peak
            x = next_x
            y = next_y
            plane.move(climber, x, y)
            plane.extend("climb", x, y)
            plane.path("window", circle(x, y, reach), closed=True, state="active")

        # Peaks closer together than half a window are the same peak, reached by different routes.
        found = -1
        for k in range(len(peaks)):
            dx = plane.x(peaks[k]) - x
            dy = plane.y(peaks[k]) - y
            if found < 0 and dx * dx + dy * dy < reach * reach / 4.0:
                found = k
        if found < 0:
            found = len(peaks)
            peaks.append(climber)
            plane.group(climber, found)
            t.set("peaks", len(peaks))
        else:
            plane.remove(climber)
        plane.mark(points[i], "idle")
        plane.group(points[i], found)
        assignment.append(found)
    plane.path("window", [])
    plane.path("climb", [])
    return assignment


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Window")
    t.legend("path", "Climb")
    plane = t.plane("data", input["plane"])
    xs = [float(x) for x, _ in input["points"]]
    ys = [float(y) for _, y in input["points"]]
    reach = float(input["bandwidth"])
    plane.set_field(31, 31, lambda x, y: density(xs, ys, reach, x, y), relief=input["relief"])
    points = [plane.add(xs[i], ys[i]) for i in range(len(xs))]
    t.set("bandwidth", reach)
    mean_shift(plane, t, points, reach, input["max_steps"])
