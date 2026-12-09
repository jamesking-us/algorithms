"""Verlet integration: step a simulation forward from the last two positions instead of position and velocity.

Newton's law gives each particle an acceleration a(x). Verlet's rule finds the next position from the
current one and the one before: x_next = 2x - x_prev + a(x) dt^2. Velocities are never stored; when they
are wanted, they come from positions: (x_next - x_prev) / (2 dt). The rule is time-reversible and keeps
the energy of a spring or orbit from drifting, where forward Euler (x += v dt, v += a dt) gains energy
every step. Because it works on positions, constraints are easy: move the particles back to where they
should be, and the velocities follow.
"""

from algoviz import TracedPlane, TracedPlot, Tracer

Point = tuple[float, float]


def oscillator(plane: TracedPlane, chart: TracedPlot, start: Point, velocity: Point, dt: float, steps: int) -> None:
    """A particle on a spring to the origin (acceleration -x), stepped by forward Euler and by Verlet side by side.
    The energy is half the speed squared plus half the distance squared."""
    ex, ey = start  # Euler keeps position and velocity
    evx, evy = velocity
    euler = plane.add(ex, ey, "Euler")
    plane.mark(euler, "active")
    plane.path("Euler path", [(ex, ey)], state="active")
    chart.add("Euler", 0, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey))
    x, y = start  # Verlet keeps this position and the one before, found by a Taylor step back in time
    px = x - velocity[0] * dt + 0.5 * -x * dt * dt
    py = y - velocity[1] * dt + 0.5 * -y * dt * dt
    verlet = plane.add(x, y, "Verlet")
    plane.mark(verlet, "tree")
    plane.path("Verlet path", [(x, y)], state="tree")
    for step in range(1, steps + 1):
        ax, ay = -ex, -ey  # forward Euler: move with the old velocity, then update it with the old force
        ex, ey = ex + evx * dt, ey + evy * dt
        evx, evy = evx + ax * dt, evy + ay * dt
        plane.move(euler, ex, ey)
        plane.extend("Euler path", ex, ey)
        chart.add("Euler", step, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey))
        ax, ay = -x, -y  # Verlet
        nx = 2.0 * x - px + ax * dt * dt
        ny = 2.0 * y - py + ay * dt * dt
        vx = (nx - px) / (2.0 * dt)  # the velocity at the current position, from its neighbours in time
        vy = (ny - py) / (2.0 * dt)
        chart.add("Verlet", step - 1, 0.5 * (vx * vx + vy * vy) + 0.5 * (x * x + y * y))
        px, py, x, y = x, y, nx, ny
        plane.move(verlet, x, y)
        plane.extend("Verlet path", x, y)


def chain_forces(xs: list[float], ys: list[float], stiffness: float, gravity: float) -> tuple[list[float], list[float]]:
    """Acceleration of every particle: springs of rest length 0 to each neighbour, and gravity."""
    n = len(xs)
    ax = [0.0] * n
    ay = [-gravity] * n
    for i in range(n - 1):
        fx = stiffness * (xs[i + 1] - xs[i])
        fy = stiffness * (ys[i + 1] - ys[i])
        ax[i] += fx
        ay[i] += fy
        ax[i + 1] -= fx
        ay[i + 1] -= fy
    return ax, ay


def chain_potential(xs: list[float], ys: list[float], stiffness: float, gravity: float) -> float:
    """Energy stored in the springs plus height energy of every particle."""
    total = 0.0
    for i in range(len(xs) - 1):
        dx = xs[i + 1] - xs[i]
        dy = ys[i + 1] - ys[i]
        total += 0.5 * stiffness * (dx * dx + dy * dy)
    for y in ys:
        total += gravity * y
    return total


def chain(plane: TracedPlane, chart: TracedPlot, n: int, spacing: float, stiffness: float, gravity: float,
          dt: float, steps: int, show_every: int) -> None:
    """A chain of springs pinned at both ends, released straight and level. Energy is measured with central
    differences, so it is the energy at the step before the newest positions."""
    xs = [i * spacing for i in range(n)]
    ys = [0.0] * n
    points = [plane.add(x, y) for x, y in zip(xs, ys, strict=True)]
    plane.mark_all([points[0], points[-1]], "pivot")
    plane.mark_all(points[1:-1], "done")
    plane.path("chain", list(zip(xs, ys, strict=True)))
    ax, ay = chain_forces(xs, ys, stiffness, gravity)
    pxs, pys = xs[:], ys[:]  # released at rest: the previous positions are a Taylor step back in time
    for i in range(1, n - 1):
        pxs[i] = xs[i] - 0.5 * ax[i] * dt * dt
        pys[i] = ys[i] - 0.5 * ay[i] * dt * dt
    for step in range(1, steps + 1):
        ax, ay = chain_forces(xs, ys, stiffness, gravity)
        nxs, nys = xs[:], ys[:]
        kinetic = 0.0
        for i in range(1, n - 1):  # the ends are pinned
            nxs[i] = 2.0 * xs[i] - pxs[i] + ax[i] * dt * dt
            nys[i] = 2.0 * ys[i] - pys[i] + ay[i] * dt * dt
            vx = (nxs[i] - pxs[i]) / (2.0 * dt)
            vy = (nys[i] - pys[i]) / (2.0 * dt)
            kinetic += 0.5 * (vx * vx + vy * vy)
        if (step - 1) % show_every == 0:
            potential = chain_potential(xs, ys, stiffness, gravity)
            chart.add("kinetic", step - 1, kinetic)
            chart.add("potential", step - 1, potential)
            chart.add("total", step - 1, kinetic + potential)
        pxs, pys, xs, ys = xs, ys, nxs, nys
        if step % show_every == 0 or step == steps:
            for i in range(1, n - 1):
                plane.move(points[i], xs[i], ys[i])
            plane.path("chain", list(zip(xs, ys, strict=True)))


def rope(plane: TracedPlane, chart: TracedPlot, t: Tracer, n: int, length: float, gravity: float, dt: float,
         steps: int, iterations: int, show_every: int) -> None:
    """A rope of n particles pinned at its left end, released level. Each link should keep its length; after
    every Verlet step the links are pulled back towards it a few times (Jakobsen's relaxation, with his
    square-root-free approximation of the correction)."""
    xs = [i * length for i in range(n)]
    ys = [0.0] * n
    pxs, pys = xs[:], ys[:]  # released at rest
    points = [plane.add(x, y) for x, y in zip(xs, ys, strict=True)]
    plane.mark(points[0], "pivot")
    plane.mark_all(points[1:], "done")
    plane.path("rope", list(zip(xs, ys, strict=True)))
    worst = 0.0
    for step in range(1, steps + 1):
        for i in range(1, n):
            nx = 2.0 * xs[i] - pxs[i]
            ny = 2.0 * ys[i] - pys[i] - gravity * dt * dt
            pxs[i], pys[i] = xs[i], ys[i]
            xs[i], ys[i] = nx, ny
        for _ in range(iterations):
            for i in range(n - 1):
                dx = xs[i + 1] - xs[i]
                dy = ys[i + 1] - ys[i]
                # (L^2 / (d^2 + L^2) - 1/2) is close to (L - d) / (2d) when d is near L: half the stretch each
                f = length * length / (dx * dx + dy * dy + length * length) - 0.5
                if i == 0:  # the pinned end does not move; the other end takes the whole correction
                    xs[i + 1] += 2.0 * f * dx
                    ys[i + 1] += 2.0 * f * dy
                else:
                    xs[i] -= f * dx
                    ys[i] -= f * dy
                    xs[i + 1] += f * dx
                    ys[i + 1] += f * dy
        stretch = 0.0  # the worst link, as (d^2 - L^2) / L^2: about twice the relative stretch
        for i in range(n - 1):
            dx = xs[i + 1] - xs[i]
            dy = ys[i + 1] - ys[i]
            s = (dx * dx + dy * dy - length * length) / (length * length)
            stretch = max(stretch, s, -s)
        worst = max(worst, stretch)
        if step % show_every == 0 or step == steps:
            kinetic = 0.0
            potential = 0.0
            for i in range(1, n):
                vx = (xs[i] - pxs[i]) / dt  # Verlet's velocity: the last move over the time step
                vy = (ys[i] - pys[i]) / dt
                kinetic += 0.5 * (vx * vx + vy * vy)
                potential += gravity * ys[i]
            for i in range(1, n):
                plane.move(points[i], xs[i], ys[i])
            plane.path("rope", list(zip(xs, ys, strict=True)))
            chart.add("kinetic", step, kinetic)
            chart.add("potential", step, potential)
            chart.add("total", step, kinetic + potential)
            t.set("worst stretch", worst)


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    system = input["system"]
    dt = input["dt"]
    t.set("dt", dt)
    if system == "oscillator":
        t.legend("active", "Forward Euler")
        t.legend("tree", "Verlet")
        plane.add(0.0, 0.0, "anchor", "diamond")
        chart = t.plot("energy", ["Verlet", "Euler"], "step", "energy")
        oscillator(plane, chart, (input["x"], input["y"]), (input["vx"], input["vy"]), dt, input["steps"])
        return
    t.legend("pivot", "Pinned")
    t.legend("done", "Particle")
    chart = t.plot("energy", ["kinetic", "potential", "total"], "step", "energy")
    if system == "chain":
        chain(plane, chart, input["particles"], input["spacing"], input["stiffness"], input["gravity"], dt,
              input["steps"], input["show_every"])
    else:
        rope(plane, chart, t, input["particles"], input["length"], input["gravity"], dt, input["steps"],
             input["iterations"], input["show_every"])
