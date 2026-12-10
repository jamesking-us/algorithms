"""Newton's method for minimization: model the function by its quadratic bowl and jump to the bottom.

At each point take the gradient g and the Hessian H (the second derivatives) and solve
H·d = −g for the step d. Near a minimum this squares the error at every step. Where H is not
positive definite the bowl is a saddle or a cap and the jump goes the wrong way; the damped
version then adds a multiple of the identity to H, and halves the step until f goes down.
"""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

LN10 = 2.302585092994046
MAX_HALVINGS = 30

# A surface is [well, pull, valley, bend]:
# f = well·(x² − 1)² + pull·(x − 1)² + valley·(y − bend·x²)²
# a double well in x, a pull towards x = 1, and a valley along the curve y = bend·x².
Surface = list[float]


def value(s: Surface, x: float, y: float) -> float:
    """The function to minimise. Lower is better."""
    well, pull, valley, bend = s
    w = x * x - 1.0
    r = y - bend * x * x
    return well * w * w + pull * (x - 1.0) * (x - 1.0) + valley * r * r


def gradient(s: Surface, x: float, y: float) -> tuple[float, float]:
    """The first derivatives: which way and how steeply f rises."""
    well, pull, valley, bend = s
    r = y - bend * x * x
    gx = 4.0 * well * x * (x * x - 1.0) + 2.0 * pull * (x - 1.0) - 4.0 * valley * bend * x * r
    gy = 2.0 * valley * r
    return gx, gy


def hessian(s: Surface, x: float, y: float) -> tuple[float, float, float]:
    """The second derivatives (hxx, hxy, hyy): how the slope itself changes. H is symmetric."""
    well, pull, valley, bend = s
    r = y - bend * x * x
    hxx = well * (12.0 * x * x - 4.0) + 2.0 * pull - 4.0 * valley * bend * r + 8.0 * valley * bend * bend * x * x
    hxy = -4.0 * valley * bend * x
    hyy = 2.0 * valley
    return hxx, hxy, hyy


def shape(hxx: float, hxy: float, hyy: float) -> str:
    """What the quadratic model looks like, from the signs of det H and hxx."""
    det = hxx * hyy - hxy * hxy
    if det > 0:
        return "positive definite: a bowl" if hxx > 0 else "negative definite: a cap"
    return "indefinite: a saddle" if det < 0 else "singular: a trough"


def slope_digits(gx: float, gy: float) -> float:
    """log₁₀ of the length of the gradient, from its square, so that no square root is needed."""
    gg = max(gx * gx + gy * gy, 1e-32)
    return fmath.log(gg) / (2.0 * LN10)


def clamp(v: float, low: float, high: float) -> float:
    return min(max(v, low), high)


def show(table: TracedGrid, row: int, a: float, b: float) -> None:
    table.set_real(row, 0, a)
    table.set_real(row, 1, b)


def race(
    plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer, s: Surface, start: list[float],
    damped: bool, rate: float, tolerance: float, max_steps: int,
) -> tuple[float, float]:
    """Newton's method and gradient descent from the same start, a step each in turn. Returns Newton's point."""
    limit = tolerance * tolerance  # compare squared lengths, so no square root is needed
    x, y = start
    newton = plane.add(x, y, "Newton")
    plane.path("Newton trail", [(x, y)], state="path")
    gd_x, gd_y = start
    descent = plane.add(gd_x, gd_y, "gradient descent")
    plane.path("descent trail", [(gd_x, gd_y)], state="visited")
    gx, gy = gradient(s, x, y)
    chart.add("Newton", 0, slope_digits(gx, gy))
    chart.add("gradient descent", 0, slope_digits(gx, gy))
    newton_running = gx * gx + gy * gy >= limit
    descent_running = newton_running

    for step in range(1, max_steps + 1):
        if not newton_running and not descent_running:
            break
        t.set("step", step)
        if newton_running:
            plane.probe(newton)
            gx, gy = gradient(s, x, y)
            hxx, hxy, hyy = hessian(s, x, y)
            show(table, 0, gx, gy)
            show(table, 1, hxx, hxy)
            show(table, 2, hxy, hyy)
            t.set("Hessian", shape(hxx, hxy, hyy))
            # Damping: shift H by a multiple of the identity until it is a bowl.
            shift = 0.0
            if damped:
                while not (hxx + shift > 0 and (hxx + shift) * (hyy + shift) - hxy * hxy > 0):
                    shift = 1.0 if shift == 0.0 else 2.0 * shift
                t.set("shift", shift)
            a = hxx + shift
            d = hyy + shift
            det = a * d - hxy * hxy
            if det == 0.0:
                t.note("The Hessian is singular: H·d = −g has no single solution")
                newton_running = False
            else:
                # Solve H·d = −g by Cramer's rule.
                dx = -(d * gx - hxy * gy) / det
                dy = -(a * gy - hxy * gx) / det
                show(table, 3, dx, dy)
                alpha = 1.0
                if damped:  # halve the step until f goes down
                    here = value(s, x, y)
                    halvings = 0
                    while value(s, x + alpha * dx, y + alpha * dy) > here and halvings < MAX_HALVINGS:
                        alpha = alpha / 2.0
                        halvings += 1
                    t.set("step length", alpha)
                nx = clamp(x + alpha * dx, plane.x_min(), plane.x_max())
                ny = clamp(y + alpha * dy, plane.y_min(), plane.y_max())
                plane.path("Newton step", [(x, y), (nx, ny)], state="frontier")
                x, y = nx, ny
                plane.move(newton, x, y)
                plane.extend("Newton trail", x, y)
                gx, gy = gradient(s, x, y)
                chart.add("Newton", step, slope_digits(gx, gy))
                if gx * gx + gy * gy < limit:
                    newton_running = False
                    plane.path("Newton step", [])
                    hxx, hxy, hyy = hessian(s, x, y)
                    t.set("Hessian", shape(hxx, hxy, hyy))
                    plane.mark(newton, "done" if hxx * hyy - hxy * hxy > 0 and hxx > 0 else "rejected")
                    t.set("Newton stopped after", step)
        if descent_running:
            gx, gy = gradient(s, gd_x, gd_y)
            gd_x = clamp(gd_x - rate * gx, plane.x_min(), plane.x_max())
            gd_y = clamp(gd_y - rate * gy, plane.y_min(), plane.y_max())
            plane.move(descent, gd_x, gd_y)
            plane.extend("descent trail", gd_x, gd_y)
            gx, gy = gradient(s, gd_x, gd_y)
            chart.add("gradient descent", step, slope_digits(gx, gy))
            if gx * gx + gy * gy < limit:
                descent_running = False
                plane.mark(descent, "done")
                t.set("gradient descent stopped after", step)

    if newton_running or descent_running:
        t.note(f"Reached the steps limit, {max_steps}")
    return x, y


def run(input: dict, t: Tracer) -> None:
    s = input["surface"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(41, 41, lambda x, y: fmath.log(1.0 + value(s, x, y)))
    t.legend("path", "Newton's method")
    t.legend("visited", "Gradient descent")
    t.legend("frontier", "Newton step")
    t.legend("done", "Minimum")
    t.legend("rejected", "Not a minimum")
    t.note("The colours show log(1 + f), so that the floor of a deep valley stands out")
    table = t.table("Newton", ["gradient g", "Hessian row 1", "Hessian row 2", "step d"], ["x", "y"])
    chart = t.plot("slope", ["gradient descent", "Newton"], "step", "log₁₀ of the slope")
    race(plane, table, chart, t, s, input["start"], input["damped"], input["rate"], input["tolerance"],
         input["max_steps"])
