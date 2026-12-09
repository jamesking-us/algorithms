"""The Gray-Scott model: two chemicals that react and diffuse, and spots or stripes that appear by themselves.

Every cell of a grid holds amounts u and v of two chemicals. U is fed in at rate F; the reaction U + 2V -> 3V
turns U into V at rate u * v * v; V is removed at rate F + k. Both spread to the neighbouring cells, U twice as
fast as V. With dt = 1, each step computes, from the old grid,

    u' = u + (Du * laplacian(u) - u * v * v + F * (1 - u))
    v' = v + (Dv * laplacian(v) + u * v * v - (F + k) * v)

where the laplacian is the weighted sum of the eight cells around (0.2 for each side, 0.05 for each corner)
minus the cell itself. The grid wraps round at the edges. Small changes to F and k give spots that divide, worms,
or nothing at all.
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer

SIDE = 0.2
CORNER = 0.05
DEAD = 0.01  # below this everywhere, v has died out


def laplacian(a: list[list[float]], r: int, c: int) -> float:
    """How much more of a chemical the cells around (r, c) hold than (r, c) itself, weighted."""
    n = len(a)
    up, down = (r + n - 1) % n, (r + 1) % n
    left, right = (c + n - 1) % n, (c + 1) % n
    sides = a[up][c] + a[r][right] + a[down][c] + a[r][left]
    corners = a[up][left] + a[up][right] + a[down][right] + a[down][left]
    return SIDE * sides + CORNER * corners - a[r][c]


def step(u: list[list[float]], v: list[list[float]], feed: float, kill: float, du: float,
         dv: float) -> tuple[list[list[float]], list[list[float]]]:
    """One time step for every cell at once. Returns the new u and v."""
    n = len(u)
    new_u = [[0.0] * n for _ in range(n)]
    new_v = [[0.0] * n for _ in range(n)]
    for r in range(n):
        for c in range(n):
            a = u[r][c]
            b = v[r][c]
            reaction = a * b * b
            new_u[r][c] = a + (du * laplacian(u, r, c) - reaction + feed * (1.0 - a))
            new_v[r][c] = b + (dv * laplacian(v, r, c) + reaction - (feed + kill) * b)
    return new_u, new_v


def total(a: list[list[float]]) -> float:
    """The sum over all cells, in reading order."""
    s = 0.0
    for row in a:
        for x in row:
            s += x
    return s


def largest(a: list[list[float]]) -> float:
    """The largest value in any cell."""
    m = a[0][0]
    for row in a:
        for x in row:
            if x > m:
                m = x
    return m


def show(plane: TracedPlane, chart: TracedPlot, t: Tracer, v: list[list[float]], steps: int) -> None:
    """Colour the plane with v (row 0 of the grid along the top) and chart its average."""
    n = len(v)
    t.set("step", steps)
    plane.set_field(n, n, lambda x, y: v[n - 1 - int(y)][int(x)])
    chart.add("average v", steps, total(v) / (n * n))


def gray_scott(plane: TracedPlane, chart: TracedPlot, t: Tracer, u: list[list[float]], v: list[list[float]],
               feed: float, kill: float, du: float, dv: float, steps: int, show_every: int) -> list[list[float]]:
    """Run `steps` steps, showing the grid every `show_every` of them, and stop early if v dies out. Returns v."""
    show(plane, chart, t, v, 0)
    for s in range(1, steps + 1):
        u, v = step(u, v, feed, kill, du, dv)
        if s % show_every == 0 or s == steps:
            show(plane, chart, t, v, s)
            if largest(v) < DEAD:
                t.note("v is below 0.01 in every cell: the reaction has died out, and the grid will end up uniform.")
                break
    return v


def run(input: dict, t: Tracer) -> None:
    n = input["size"]
    prng = Prng(input["seed"])
    u = [[1.0] * n for _ in range(n)]
    v = [[0.0] * n for _ in range(n)]
    for _ in range(input["drops"]):
        top = prng.next_int(n)
        left = prng.next_int(n)
        for r in range(top, top + 3):
            for c in range(left, left + 3):
                u[r % n][c % n] = 0.5
                v[r % n][c % n] = 0.5
    plane = t.plane("v", {"x_min": 0, "x_max": n - 1, "y_min": 0, "y_max": n - 1})
    chart = t.plot("reaction", ["average v"], "step", "v")
    t.set("F", input["feed"])
    t.set("k", input["kill"])
    gray_scott(plane, chart, t, u, v, input["feed"], input["kill"], input["du"], input["dv"], input["steps"],
               input["show_every"])
