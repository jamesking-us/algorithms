"""Nelder-Mead: move a triangle downhill by reflecting, expanding, contracting and shrinking it, using values alone."""

from algoviz import TracedPlane, TracedPlot, Tracer

# A surface is [cx, cy, a, b, c, bend]. With dx and dy measured from (cx, cy),
# f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)². The first three terms make a tilted bowl;
# the last bends its floor into a curved valley along y = x².
Surface = list[float]

REFLECT = 1.0  # the reflected point is as far beyond the centroid as the worst corner is before it
EXPAND = 2.0  # an expansion goes twice as far
CONTRACT = 0.5  # a contraction goes half as far
SHRINK = 0.5  # a shrink halves every corner's distance to the best one


def value(surface: Surface, x: float, y: float) -> float:
    """The function to minimise. Lower is better."""
    cx, cy, a, b, c, bend = surface
    dx = x - cx
    dy = y - cy
    ridge = y - x * x
    return a * dx * dx + b * dy * dy + c * dx * dy + bend * ridge * ridge


def ranking(values: list[float]) -> list[int]:
    """The corners from best (lowest value) to worst. Of equal values the earlier corner ranks higher."""
    order = [0, 1, 2]
    for i in range(1, 3):
        k = i
        while k > 0 and values[order[k]] < values[order[k - 1]]:
            order[k], order[k - 1] = order[k - 1], order[k]
            k -= 1
    return order


def nelder_mead(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, surface: Surface, start: list[list[float]],
    tolerance: float, max_iterations: int,
) -> tuple[float, float]:
    """Improve the triangle until its corners' values differ by less than the tolerance. Return the best corner."""
    xs = [start[k][0] for k in range(3)]
    ys = [start[k][1] for k in range(3)]
    values = [0.0, 0.0, 0.0]
    corners = []
    for k in range(3):
        corners.append(plane.add(xs[k], ys[k], label="ABC"[k]))
        plane.probe(corners[k])
        values[k] = value(surface, xs[k], ys[k])
    plane.path("simplex", list(zip(xs, ys)), closed=True)
    roles = ["idle", "idle", "idle"]
    evaluations = 3

    for iteration in range(max_iterations + 1):
        best, middle, worst = ranking(values)
        # Colour the best and the worst corner, changing only the marks that are out of date.
        for corner, role in ((best, "done"), (middle, "idle"), (worst, "active")):
            if roles[corner] != role:
                roles[corner] = role
                plane.mark(corners[corner], role)
        chart.add("best value", iteration, values[best])
        if values[worst] - values[best] < tolerance:
            t.note("The corners' values agree to within the tolerance: the triangle has closed in on a minimum")
            break
        if iteration == max_iterations:
            t.note(f"Reached the iterations limit, {max_iterations}")
            break
        t.set("iteration", iteration + 1)

        # Everything happens on the line from the worst corner through the centroid of the other two.
        ox = (xs[best] + xs[middle]) / 2.0
        oy = (ys[best] + ys[middle]) / 2.0
        rx = ox + REFLECT * (ox - xs[worst])
        ry = oy + REFLECT * (oy - ys[worst])
        reflected = plane.add(rx, ry, label="reflect", shape="diamond")
        plane.probe(reflected)
        reflected_value = value(surface, rx, ry)
        evaluations += 1
        trials = [reflected]
        new_x, new_y, new_value = rx, ry, reflected_value
        move = "reflect"

        if reflected_value < values[best]:
            # Better than every corner: this direction is good, so try going twice as far.
            ex = ox + EXPAND * (rx - ox)
            ey = oy + EXPAND * (ry - oy)
            expanded = plane.add(ex, ey, label="expand", shape="diamond")
            plane.probe(expanded)
            expanded_value = value(surface, ex, ey)
            evaluations += 1
            trials.append(expanded)
            if expanded_value < reflected_value:
                plane.mark(reflected, "rejected")
                new_x, new_y, new_value = ex, ey, expanded_value
                move = "expand"
            else:
                plane.mark(expanded, "rejected")
        elif reflected_value >= values[middle]:
            # No better than the middle corner: the step was too long. Try a point between.
            if reflected_value < values[worst]:
                cx = ox + CONTRACT * (rx - ox)  # outside: halfway out towards the reflected point
                cy = oy + CONTRACT * (ry - oy)
                to_beat = reflected_value
            else:
                cx = ox + CONTRACT * (xs[worst] - ox)  # inside: halfway back towards the worst corner
                cy = oy + CONTRACT * (ys[worst] - oy)
                to_beat = values[worst]
            contracted = plane.add(cx, cy, label="contract", shape="diamond")
            plane.probe(contracted)
            contracted_value = value(surface, cx, cy)
            evaluations += 1
            trials.append(contracted)
            plane.mark(reflected, "rejected")
            if contracted_value < to_beat:
                new_x, new_y, new_value = cx, cy, contracted_value
                move = "contract"
            else:
                plane.mark(contracted, "rejected")
                move = "shrink"

        t.set("move", move)
        if move == "shrink":
            # Nothing on the line helps: pull both other corners halfway towards the best one.
            plane.remove_all(trials)
            for k in (middle, worst):
                xs[k] = xs[best] + SHRINK * (xs[k] - xs[best])
                ys[k] = ys[best] + SHRINK * (ys[k] - ys[best])
                plane.move(corners[k], xs[k], ys[k])
                plane.probe(corners[k])
                values[k] = value(surface, xs[k], ys[k])
                evaluations += 1
        else:
            # The worst corner jumps to the accepted point.
            xs[worst], ys[worst], values[worst] = new_x, new_y, new_value
            plane.move(corners[worst], new_x, new_y)
            plane.remove_all(trials)
        plane.path("simplex", list(zip(xs, ys)), closed=True)
        t.set("evaluations", evaluations)

    best = ranking(values)[0]
    plane.mark(corners[best], "path")
    return xs[best], ys[best]


def run(input: dict, t: Tracer) -> None:
    surface = input["surface"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(41, 41, lambda x, y: value(surface, x, y))
    t.legend("done", "Best corner")
    t.legend("active", "Worst corner")
    t.note("Lower is better. The method sees only values at points, never a slope")
    chart = t.plot("progress", ["best value"], "iteration", "value")
    nelder_mead(plane, chart, t, surface, input["start"], input["tolerance"], input["max_iterations"])
