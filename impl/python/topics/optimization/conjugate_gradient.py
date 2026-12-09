"""Conjugate gradient: solve A·x = b for a symmetric positive definite A, raced against steepest descent."""

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer

# Solving A·x = b is the same as minimising f(x) = ½·xᵀ·A·x − bᵀ·x: its gradient is A·x − b, so
# the residual r = b − A·x points straight downhill and is zero exactly at the solution.


def times(a: list[list[float]], v: list[float]) -> list[float]:
    """The matrix-vector product A·v."""
    return [a[0][0] * v[0] + a[0][1] * v[1], a[1][0] * v[0] + a[1][1] * v[1]]


def dot(u: list[float], v: list[float]) -> float:
    return u[0] * v[0] + u[1] * v[1]


def energy(a: list[list[float]], b: list[float], x: float, y: float) -> float:
    """f(x) = ½·xᵀ·A·x − bᵀ·x, the bowl both methods go down."""
    v = [x, y]
    return 0.5 * dot(v, times(a, v)) - dot(b, v)


def residual(a: list[list[float]], b: list[float], x: list[float]) -> list[float]:
    """r = b − A·x: how far A·x is from b, and the downhill direction."""
    ax = times(a, x)
    return [b[0] - ax[0], b[1] - ax[1]]


def show(vectors: TracedGrid, row: int, v: list[float]) -> None:
    vectors.set_real(row, 0, v[0])
    vectors.set_real(row, 1, v[1])


def race(
    plane: TracedPlane, vectors: TracedGrid, chart: TracedPlot, t: Tracer, a: list[list[float]], b: list[float],
    start: list[float], tolerance: float, max_steps: int,
) -> tuple[list[float], list[float]]:
    """Run both methods from the same start, one step each in turn, until the residual is below the tolerance."""
    limit = tolerance * tolerance  # compare squared lengths, so no square root is needed

    # Conjugate gradient: the first direction is the residual itself.
    x = list(start)
    r = residual(a, b, x)
    p = list(r)
    rr = dot(r, r)
    show(vectors, 0, x)
    show(vectors, 1, r)
    show(vectors, 2, p)
    cg = plane.add(x[0], x[1], label="conjugate gradient")
    plane.path("conjugate gradient trail", [(x[0], x[1])], state="tree")
    chart.add("conjugate gradient", 0, rr)

    # Steepest descent: always along the residual, as far as the bowl keeps going down.
    sd_x = list(start)
    sd_r = residual(a, b, sd_x)
    sd_rr = dot(sd_r, sd_r)
    sd = plane.add(sd_x[0], sd_x[1], label="steepest descent")
    plane.path("steepest descent trail", [(sd_x[0], sd_x[1])], state="active")
    chart.add("steepest descent", 0, sd_rr)

    cg_running = rr >= limit
    sd_running = sd_rr >= limit
    for step in range(1, max_steps + 1):
        if not cg_running and not sd_running:
            break
        t.set("step", step)
        if cg_running:
            ap = times(a, p)
            # Go along p to the lowest point of the bowl on that line.
            alpha = rr / dot(p, ap)
            t.set("alpha", alpha)
            plane.path("direction", [(x[0], x[1]), (x[0] + alpha * p[0], x[1] + alpha * p[1])], state="frontier")
            x = [x[0] + alpha * p[0], x[1] + alpha * p[1]]
            r = [r[0] - alpha * ap[0], r[1] - alpha * ap[1]]
            show(vectors, 0, x)
            show(vectors, 1, r)
            plane.move(cg, x[0], x[1])
            plane.extend("conjugate gradient trail", x[0], x[1])
            rr_next = dot(r, r)
            chart.add("conjugate gradient", step, rr_next)
            if rr_next < limit:
                cg_running = False
                plane.mark(cg, "done")
                plane.path("direction", [])
                t.set("conjugate gradient solved after", step)
            else:
                # The next direction: the new residual plus a share of the old direction, chosen so that
                # the two are conjugate (pᵀ·A·p_next = 0) and no later step undoes the progress made along p.
                beta = rr_next / rr
                t.set("beta", beta)
                p = [r[0] + beta * p[0], r[1] + beta * p[1]]
                show(vectors, 2, p)
                rr = rr_next
        if sd_running:
            ar = times(a, sd_r)
            alpha = sd_rr / dot(sd_r, ar)
            sd_x = [sd_x[0] + alpha * sd_r[0], sd_x[1] + alpha * sd_r[1]]
            sd_r = [sd_r[0] - alpha * ar[0], sd_r[1] - alpha * ar[1]]
            sd_rr = dot(sd_r, sd_r)
            plane.move(sd, sd_x[0], sd_x[1])
            plane.extend("steepest descent trail", sd_x[0], sd_x[1])
            chart.add("steepest descent", step, sd_rr)
            if sd_rr < limit:
                sd_running = False
                plane.mark(sd, "done")
                t.set("steepest descent solved after", step)

    if cg_running or sd_running:
        t.note(f"Reached the steps limit, {max_steps}")
    return x, sd_x


def run(input: dict, t: Tracer) -> None:
    a = input["matrix"]
    b = input["rhs"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(41, 41, lambda x, y: energy(a, b, x, y))
    # The exact answer, by Cramer's rule, so the reader can see where both walks are going.
    det = a[0][0] * a[1][1] - a[0][1] * a[1][0]
    answer = plane.add((b[0] * a[1][1] - a[0][1] * b[1]) / det, (a[0][0] * b[1] - b[0] * a[1][0]) / det,
                       label="solution", shape="diamond")
    plane.mark(answer, "target")
    t.legend("frontier", "Search direction")
    t.legend("tree", "Conjugate gradient")
    t.legend("active", "Steepest descent")
    t.note("Solving A·x = b is going down the bowl ½·xᵀAx − bᵀx; the residual b − A·x points downhill")
    vectors = t.table("conjugate gradient", ["x", "residual r", "direction p"], ["1", "2"])
    chart = t.plot("residual", ["conjugate gradient", "steepest descent"], "step", "squared length of the residual")
    race(plane, vectors, chart, t, a, b, input["start"], input["tolerance"], input["max_steps"])
