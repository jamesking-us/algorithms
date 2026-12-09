"""Coordinate descent: minimise along one axis at a time, raced against gradient descent from the same start."""

from algoviz import TracedPlane, TracedPlot, Tracer

# A bowl is [cx, cy, a, b, c]: f = a·dx² + b·dy² + c·dx·dy with dx and dy measured from its
# lowest point (cx, cy). The cross term c tilts the bowl away from the axes; 4ab > c² keeps it a bowl.
Bowl = list[float]


def value(bowl: Bowl, x: float, y: float) -> float:
    """The function to minimise. Lower is better."""
    cx, cy, a, b, c = bowl
    dx = x - cx
    dy = y - cy
    return a * dx * dx + b * dy * dy + c * dx * dy


def gradient(bowl: Bowl, x: float, y: float) -> tuple[float, float]:
    """The slope along x and along y."""
    cx, cy, a, b, c = bowl
    dx = x - cx
    dy = y - cy
    return 2.0 * a * dx + c * dy, 2.0 * b * dy + c * dx


def best_x(bowl: Bowl, y: float) -> float:
    """The lowest point of the bowl along the horizontal line through y: where the slope along x is zero."""
    cx, cy, a, _, c = bowl
    return cx - c * (y - cy) / (2.0 * a)


def best_y(bowl: Bowl, x: float) -> float:
    """The lowest point along the vertical line through x."""
    cx, cy, _, b, c = bowl
    return cy - c * (x - cx) / (2.0 * b)


def race(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, bowl: Bowl, start: tuple[float, float], rate: float,
    tolerance: float, max_steps: int,
) -> tuple[tuple[float, float], tuple[float, float]]:
    """One step of each method in turn until both have settled or the steps run out. Return where each ends."""
    cd_x, cd_y = start
    gd_x, gd_y = start
    coordinate = plane.add(cd_x, cd_y, label="coordinate")
    plane.path("coordinate trail", [(cd_x, cd_y)], state="tree")
    gradient_walker = plane.add(gd_x, gd_y, label="gradient")
    plane.path("gradient trail", [(gd_x, gd_y)], state="active")
    chart.add("coordinate", 0, value(bowl, cd_x, cd_y))
    chart.add("gradient", 0, value(bowl, gd_x, gd_y))
    cd_running = True
    gd_running = True
    limit = tolerance * tolerance  # compare squared slopes, so no square root is needed

    for step in range(1, max_steps + 1):
        if not cd_running and not gd_running:
            break
        t.set("step", step)
        if cd_running:
            gx, gy = gradient(bowl, cd_x, cd_y)
            if gx * gx + gy * gy < limit:
                cd_running = False
                plane.mark(coordinate, "done")
                plane.path("line", [])
                t.set("coordinate settled after", step - 1)
            else:
                # Odd steps search along x, even steps along y; each jumps straight to the lowest point of its line.
                if step % 2 == 1:
                    plane.path("line", [(plane.x_min(), cd_y), (plane.x_max(), cd_y)], state="frontier")
                    cd_x = best_x(bowl, cd_y)
                else:
                    plane.path("line", [(cd_x, plane.y_min()), (cd_x, plane.y_max())], state="frontier")
                    cd_y = best_y(bowl, cd_x)
                plane.move(coordinate, cd_x, cd_y)
                plane.extend("coordinate trail", cd_x, cd_y)
                chart.add("coordinate", step, value(bowl, cd_x, cd_y))
        if gd_running:
            gx, gy = gradient(bowl, gd_x, gd_y)
            if gx * gx + gy * gy < limit:
                gd_running = False
                plane.mark(gradient_walker, "done")
                t.set("gradient settled after", step - 1)
            else:
                # Both coordinates at once, a fixed share of the slope; the edge of the map stops a step.
                gd_x = min(max(gd_x - rate * gx, plane.x_min()), plane.x_max())
                gd_y = min(max(gd_y - rate * gy, plane.y_min()), plane.y_max())
                plane.move(gradient_walker, gd_x, gd_y)
                plane.extend("gradient trail", gd_x, gd_y)
                chart.add("gradient", step, value(bowl, gd_x, gd_y))

    if cd_running or gd_running:
        t.note(f"Reached the steps limit, {max_steps}")
    return (cd_x, cd_y), (gd_x, gd_y)


def run(input: dict, t: Tracer) -> None:
    bowl = input["bowl"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(41, 41, lambda x, y: value(bowl, x, y))
    t.legend("frontier", "Line being searched")
    t.legend("tree", "Coordinate descent")
    t.legend("active", "Gradient descent")
    t.note("Lower is better. Coordinate descent changes one coordinate per step; gradient descent changes both")
    chart = t.plot("value", ["coordinate", "gradient"], "step", "value")
    race(plane, chart, t, bowl, (input["start"][0], input["start"][1]), input["rate"], input["tolerance"],
         input["max_steps"])
