"""Backtracking line search: halve a trial step until it lowers the function by enough (the Armijo condition), then take it."""

from algoviz import TracedPlane, TracedPlot, Tracer

# A surface is [cx, cy, a, b, c, bend]. With dx and dy measured from (cx, cy),
# f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)²: a tilted bowl whose floor the last term bends.
Surface = list[float]

SAMPLES = 32  # points on the drawn slice
MAX_HALVINGS = 30


def value(surface: Surface, x: float, y: float) -> float:
    """The function to minimise. Lower is better."""
    cx, cy, a, b, c, bend = surface
    dx = x - cx
    dy = y - cy
    ridge = y - x * x
    return a * dx * dx + b * dy * dy + c * dx * dy + bend * ridge * ridge


def gradient(surface: Surface, x: float, y: float) -> tuple[float, float]:
    """The slope along x and along y."""
    cx, cy, a, b, c, bend = surface
    dx = x - cx
    dy = y - cy
    ridge = y - x * x
    return 2.0 * a * dx + c * dy - 4.0 * bend * x * ridge, 2.0 * b * dy + c * dx + 2.0 * bend * ridge


def clamp(v: float, low: float, high: float) -> float:
    return min(max(v, low), high)


def descend(
    landscape: TracedPlane, slice_plane: TracedPlane, chart: TracedPlot, t: Tracer, surface: Surface,
    start: tuple[float, float], first_step: float, sufficient: float, tolerance: float, max_steps: int,
) -> tuple[float, float]:
    """Gradient descent whose every step length is found by backtracking. Return where it stops.

    The slice shows the function along the downhill direction, rescaled so that the first trial step is 1
    wide and the drop the slope predicts for it is 1 deep: the tangent line always runs from (0, 0) to
    (1, −1), and the Armijo line from (0, 0) to (1, −sufficient).
    """
    x, y = start
    walker = landscape.add(x, y, label="x")
    landscape.path("trail", [(x, y)], state="path")
    here = value(surface, x, y)
    chart.add("value", 0, here)
    limit = tolerance * tolerance  # compare squared slopes, so no square root is needed
    trials: list[int] = []
    evaluations = 0

    for step in range(1, max_steps + 1):
        landscape.probe(walker)
        gx, gy = gradient(surface, x, y)
        slope2 = gx * gx + gy * gy  # the slope along the downhill direction is −slope2
        if slope2 < limit:
            t.note("The slope is below the tolerance: stop")
            return x, y
        t.set("step", step)
        slice_plane.remove_all(trials)
        trials = []
        scale = first_step * slope2  # the drop the tangent predicts for the first trial step
        curve = []
        for k in range(SAMPLES + 1):
            share = k / SAMPLES
            along = value(surface, x - first_step * share * gx, y - first_step * share * gy)
            curve.append((share, clamp((along - here) / scale, slice_plane.y_min(), slice_plane.y_max())))
        slice_plane.path("f along the step", curve)

        alpha = first_step
        halvings = 0
        trial = landscape.add(x, y, label="trial", shape="diamond")
        while True:
            tx = x - alpha * gx
            ty = y - alpha * gy
            landscape.move(trial, clamp(tx, landscape.x_min(), landscape.x_max()),
                           clamp(ty, landscape.y_min(), landscape.y_max()))
            there = value(surface, tx, ty)
            evaluations += 1
            point = slice_plane.add(alpha / first_step,
                                    clamp((there - here) / scale, slice_plane.y_min(), slice_plane.y_max()),
                                    shape="diamond")
            slice_plane.probe(point)
            trials.append(point)
            # Armijo: the step must achieve at least a fixed share of the drop the slope promises.
            if there <= here - sufficient * alpha * slope2:
                slice_plane.mark(point, "done")
                break
            slice_plane.mark(point, "rejected")
            if halvings == MAX_HALVINGS:
                t.note("The step has shrunk to nothing without enough decrease: stop")
                landscape.remove(trial)
                return x, y
            alpha = alpha / 2.0
            halvings += 1
        t.set("halvings", halvings)
        t.set("step size", alpha)
        t.set("evaluations", evaluations)
        landscape.remove(trial)
        x, y, here = tx, ty, there
        landscape.move(walker, x, y)
        landscape.extend("trail", x, y)
        chart.add("value", step, here)

    t.note(f"Reached the steps limit, {max_steps}")
    return x, y


def run(input: dict, t: Tracer) -> None:
    surface = input["surface"]
    landscape = t.plane("landscape", input["plane"])
    landscape.set_field(41, 41, lambda x, y: value(surface, x, y))
    slice_plane = t.plane("slice", input["slice"])
    sufficient = input["sufficient"]
    slice_plane.path("tangent", [(0.0, 0.0), (1.0, -1.0)])
    slice_plane.path("Armijo line", [(0.0, 0.0), (1.0, -sufficient)], state="frontier")
    t.legend("frontier", "Armijo line")
    t.legend("done", "Accepted step")
    t.note("Lower is better. Each step goes downhill; the slice below shows the function along that direction")
    chart = t.plot("value", ["value"], "step", "value")
    descend(landscape, slice_plane, chart, t, surface, (input["start"][0], input["start"][1]), input["first_step"],
            sufficient, input["tolerance"], input["max_steps"])
