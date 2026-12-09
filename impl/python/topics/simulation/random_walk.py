"""Random walks on the square lattice: at every step, move one unit up, right, down or left at random.

After n steps a walker is typically about the square root of n from where it started, not n:
the steps point every which way and mostly cancel. A self-avoiding walk never steps onto a site
it has already visited, and so can walk itself into a dead end.
"""

import math

from algoviz import Prng, TracedPlane, TracedPlot, Tracer

DX = [0, 1, 0, -1]  # up, right, down, left
DY = [1, 0, -1, 0]
TRAILS = ["tree", "active", "done", "pivot"]  # a colour for each walker's trail, matching its group


def random_walks(plane: TracedPlane, chart: TracedPlot, walkers: int, steps: int, prng: Prng) -> list[tuple[int, int]]:
    """Several independent walkers, all starting at the origin and stepping together. Returns where they end."""
    x = [0] * walkers
    y = [0] * walkers
    points = []
    for k in range(walkers):
        points.append(plane.add(0, 0))
        plane.group(points[k], k)
        plane.path(f"walker {k + 1}", [(0, 0)], state=TRAILS[k % len(TRAILS)])
    for n in range(1, steps + 1):
        total = 0  # the sum of the squared distances from the origin
        for k in range(walkers):
            d = prng.next_int(4)
            x[k] += DX[d]
            y[k] += DY[d]
            plane.move(points[k], x[k], y[k])
            plane.extend(f"walker {k + 1}", x[k], y[k])
            total += x[k] * x[k] + y[k] * y[k]
        chart.add("distance", n, math.sqrt(total / walkers))
        chart.add("√n", n, math.sqrt(n))
    return list(zip(x, y))


def self_avoiding_walk(plane: TracedPlane, chart: TracedPlot, t: Tracer, steps: int, prng: Prng) -> list[tuple[int, int]]:
    """One walker that only steps onto sites it has not visited. Stops after `steps` or when it is trapped.

    Returns the sites it visited, in order.
    """
    x, y = 0, 0
    visited = {(0, 0)}
    sites = [(0, 0)]
    walker = plane.add(0, 0)
    plane.group(walker, 0)
    plane.path("walker 1", [(0, 0)], state=TRAILS[0])
    for n in range(1, steps + 1):
        free = [d for d in range(4) if (x + DX[d], y + DY[d]) not in visited]
        if not free:
            plane.mark(walker, "rejected")
            t.note(f"Trapped after {n - 1} steps: every neighbouring site has been visited already.")
            break
        d = free[prng.next_int(len(free))]
        x += DX[d]
        y += DY[d]
        visited.add((x, y))
        sites.append((x, y))
        plane.move(walker, x, y)
        plane.extend("walker 1", x, y)
        t.set("choices", len(free))
        chart.add("distance", n, math.sqrt(x * x + y * y))
        chart.add("√n", n, math.sqrt(n))
    return sites


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("lattice", input["plane"])
    chart = t.plot("distance", ["distance", "√n"], "steps", "distance from the start")
    prng = Prng(input["seed"])
    if input["self_avoiding"]:
        self_avoiding_walk(plane, chart, t, input["steps"], prng)
    else:
        random_walks(plane, chart, input["walkers"], input["steps"], prng)
