"""Lagrange multipliers: minimise f(x, y) on the curve g(x, y) = 0 by Newton's method on the Lagrangian.

At a constrained minimum the contour line of f through the point touches the constraint curve,
so the two gradients are parallel: ∇f = λ·∇g for some number λ, the multiplier. Together with
g = 0 that is three equations in x, y and λ. They say the Lagrangian L = f − λ·g is flat in all
three directions, and Newton's method solves them: a 3-by-3 linear system per step.
"""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

LN10 = 2.302585092994046
RING = 48  # corners of the polygons drawn for circles and ellipses
ARROW = 0.25  # gradients are drawn this many times their length

# f = (x − a)² + stretch·(y − b)², from "objective": [a, b, stretch]: elliptical contour lines round (a, b).
# g = curve·(x² + y²) + u·x + v·y − w, from "constraint": [curve, u, v, w]: a circle, or a line if curve is 0.


def square_root(value: float) -> float:
    """The square root by Newton's iteration, written out so that all four languages get the same digits.

    Starting above the root, each step at least halves the distance to it, and 60 steps are plenty
    for the sizes met here. In your own code, call the library's sqrt.
    """
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(60):
        root = (root + value / root) / 2.0
    return root


def f_value(obj: list[float], x: float, y: float) -> float:
    a, b, stretch = obj
    return (x - a) * (x - a) + stretch * (y - b) * (y - b)


def f_gradient(obj: list[float], x: float, y: float) -> tuple[float, float]:
    a, b, stretch = obj
    return 2.0 * (x - a), 2.0 * stretch * (y - b)


def g_value(con: list[float], x: float, y: float) -> float:
    curve, u, v, w = con
    return curve * (x * x + y * y) + u * x + v * y - w


def g_gradient(con: list[float], x: float, y: float) -> tuple[float, float]:
    curve, u, v, _ = con
    return 2.0 * curve * x + u, 2.0 * curve * y + v


def det3(m: list[list[float]]) -> float:
    """The determinant of a 3-by-3 matrix, expanded along the first row."""
    return (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
            - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
            + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]))


def solve3(m: list[list[float]], rhs: list[float]) -> list[float] | None:
    """Solve m·d = rhs by Cramer's rule; None if m is singular."""
    det = det3(m)
    if det == 0.0:
        return None
    answer = []
    for col in range(3):
        swapped = [[rhs[r] if c == col else m[r][c] for c in range(3)] for r in range(3)]
        answer.append(det3(swapped) / det)
    return answer


def constraint_curve(plane: TracedPlane, con: list[float], ring: list[tuple[float, float]]) -> list[tuple[float, float]]:
    """Points along g = 0: a circle, or a line long enough to cross the plane."""
    curve, u, v, w = con
    if curve != 0.0:
        cx = -u / (2.0 * curve)
        cy = -v / (2.0 * curve)
        r = square_root(w / curve + cx * cx + cy * cy)
        return [(cx + r * c, cy + r * s) for c, s in ring]
    # u·x + v·y = w: the point nearest the origin, then far along the line both ways.
    n2 = u * u + v * v
    px, py = u * w / n2, v * w / n2
    reach = (plane.x_max() - plane.x_min() + plane.y_max() - plane.y_min()) / square_root(n2)
    return [(px - reach * v, py + reach * u), (px + reach * v, py - reach * u)]


def level_set(obj: list[float], level: float, ring: list[tuple[float, float]]) -> list[tuple[float, float]]:
    """The contour line f = level: an ellipse round (a, b)."""
    a, b, stretch = obj
    rx = square_root(level)
    ry = square_root(level / stretch)
    return [(a + rx * c, b + ry * s) for c, s in ring]


def newton_lagrange(
    plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer, obj: list[float], con: list[float],
    start: list[float], tolerance: float, max_steps: int, ring: list[tuple[float, float]],
) -> tuple[float, float, float]:
    """Newton's method on ∇L = 0, where L = f − λ·g. Returns x, y and λ."""
    curve = con[0]
    _, _, stretch = obj
    x, y = start
    # The first multiplier: the λ that brings λ·∇g closest to ∇f at the start (least squares).
    fx, fy = f_gradient(obj, x, y)
    gx, gy = g_gradient(con, x, y)
    gg = gx * gx + gy * gy
    lam = (fx * gx + fy * gy) / gg if gg > 0.0 else 0.0
    point = plane.add(x, y, "x")
    plane.path("trail", [(x, y)], state="path")
    for step in range(max_steps + 1):
        fx, fy = f_gradient(obj, x, y)
        gx, gy = g_gradient(con, x, y)
        g = g_value(con, x, y)
        # ∇L: how far from flat the Lagrangian is. All three parts are zero at a solution.
        lx = fx - lam * gx
        ly = fy - lam * gy
        table.set_real(0, 0, x)
        table.set_real(0, 1, y)
        table.set_real(0, 2, lam)
        table.set_real(1, 0, lx)
        table.set_real(1, 1, ly)
        table.set_real(1, 2, -g)
        plane.path("level set of f", level_set(obj, f_value(obj, x, y), ring), closed=True, state="frontier")
        plane.path("∇f", [(x, y), (x + ARROW * fx, y + ARROW * fy)], state="active")
        plane.path("λ·∇g", [(x, y), (x + ARROW * lam * gx, y + ARROW * lam * gy)], state="pivot")
        t.set("∇f × ∇g", fx * gy - fy * gx)
        residual = lx * lx + ly * ly + g * g
        chart.add("residual", step, fmath.log(max(residual, 1e-32)) / (2.0 * LN10))
        if residual < tolerance * tolerance:
            t.set("steps", step)
            # Second-order check: is f curving up or down along the constraint? Walk along its tangent.
            tx, ty = -gy, gx
            bend = 2.0 * (1.0 - lam * curve) * tx * tx + 2.0 * (stretch - lam * curve) * ty * ty
            if bend > 0:
                plane.mark(point, "done")
                t.note("∇f = λ·∇g and g = 0, and f curves up along the constraint: a constrained minimum")
            else:
                plane.mark(point, "rejected")
                t.note("∇f = λ·∇g and g = 0, but f curves down along the constraint: this is not a minimum")
            return x, y, lam
        if step == max_steps:
            break
        t.set("step", step + 1)
        # The Jacobian of (Lx, Ly, −g) with respect to (x, y, λ).
        jacobian = [
            [2.0 - lam * 2.0 * curve, 0.0, -gx],
            [0.0, 2.0 * stretch - lam * 2.0 * curve, -gy],
            [-gx, -gy, 0.0],
        ]
        d = solve3(jacobian, [-lx, -ly, g])
        if d is None:
            t.note("The Newton system is singular here: stop")
            return x, y, lam
        x, y, lam = x + d[0], y + d[1], lam + d[2]
        if not (plane.x_min() <= x <= plane.x_max() and plane.y_min() <= y <= plane.y_max()):
            t.note("Newton's step has left the map: this start is too far from a solution")
            return x, y, lam
        plane.move(point, x, y)
        plane.extend("trail", x, y)
    t.note(f"Reached the steps limit, {max_steps}")
    return x, y, lam


def run(input: dict, t: Tracer) -> None:
    obj = input["objective"]
    con = input["constraint"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(41, 41, lambda x, y: f_value(obj, x, y))
    ring = [(fmath.cos(2.0 * fmath.PI * k / RING), fmath.sin(2.0 * fmath.PI * k / RING)) for k in range(RING)]
    t.legend("tree", "Constraint g = 0")
    t.legend("frontier", "Contour line of f")
    t.legend("active", "∇f")
    t.legend("pivot", "λ·∇g")
    t.legend("done", "Constrained minimum")
    t.legend("rejected", "Not a minimum")
    plane.path("g = 0", constraint_curve(plane, con, ring), closed=con[0] != 0.0, state="tree")
    centre = plane.add(obj[0], obj[1], "lowest f", "diamond")
    plane.mark(centre, "target")
    table = t.table("Newton on the Lagrangian", ["x, y, λ", "∇L"], ["x", "y", "λ"])
    chart = t.plot("residual", ["residual"], "step", "log₁₀ of |∇L|")
    newton_lagrange(plane, table, chart, t, obj, con, input["start"], input["tolerance"], input["max_steps"], ring)
