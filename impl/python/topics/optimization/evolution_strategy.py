"""The (1+1) evolution strategy: one parent, one mutated child per generation, and the better survives.

The child is the parent plus Gaussian noise of standard deviation sigma, the step size. The
step size adapts by the one-fifth success rule: after a success it grows by a factor `grow`,
after a failure it shrinks by grow^(1/4). It settles where about one child in five succeeds:
long steps while the way ahead is easy, short ones near the minimum.
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath

LN10 = 2.302585092994046
RING = 24  # corners of the polygon drawn for the circle of radius sigma

# A surface is [cx, cy, stretch, bend]. With dx = x − cx,
# f = dx² + stretch·(y − cy − bend·dx²)²: a round bowl when stretch is 1 and bend 0,
# a long valley bent into a parabola otherwise. Its minimum is 0, at (cx, cy).
Surface = list[float]


def value(s: Surface, x: float, y: float) -> float:
    """The function to minimise. Lower is better."""
    cx, cy, stretch, bend = s
    dx = x - cx
    r = y - cy - bend * dx * dx
    return dx * dx + stretch * r * r


def log10(v: float) -> float:
    return fmath.log(max(v, 1e-30)) / LN10


def show_reach(plane: TracedPlane, ring: list[tuple[float, float]], x: float, y: float, sigma: float) -> None:
    """Draw the circle of radius sigma round the parent: most children land within it."""
    plane.path("step size", [(x + sigma * c, y + sigma * s) for c, s in ring], closed=True, state="frontier")


def evolve(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, s: Surface, start: list[float], sigma: float, grow: float,
    generations: int, prng: Prng,
) -> tuple[float, float]:
    """Run the strategy for a number of generations. Returns the final parent."""
    shrink = fmath.exp(-fmath.log(grow) / 4.0)  # grow^(-1/4): four failures undo one success
    ring = [(fmath.cos(2.0 * fmath.PI * k / RING), fmath.sin(2.0 * fmath.PI * k / RING)) for k in range(RING)]
    x, y = start
    here = value(s, x, y)
    parent = plane.add(x, y, "parent")
    plane.path("trail", [(x, y)], state="path")
    show_reach(plane, ring, x, y, sigma)
    chart.add("value", 0, log10(here))
    chart.add("step size", 0, log10(sigma))
    successes = 0

    for generation in range(1, generations + 1):
        cx = x + sigma * prng.next_gaussian()
        cy = y + sigma * prng.next_gaussian()
        child = plane.add(cx, cy, "child")
        plane.probe(child)
        there = value(s, cx, cy)
        if there <= here:  # the child is at least as good: it replaces the parent, and the steps grow
            x, y, here = cx, cy, there
            plane.move(parent, x, y)
            plane.extend("trail", x, y)
            successes += 1
            t.set("successes", successes)
            sigma = sigma * grow
        else:  # the parent survives, and the steps shrink
            plane.mark(child, "rejected")
            sigma = sigma * shrink
        plane.remove(child)
        t.set("sigma", sigma)
        show_reach(plane, ring, x, y, sigma)
        chart.add("value", generation, log10(here))
        chart.add("step size", generation, log10(sigma))

    plane.mark(parent, "done")
    t.set("success rate", successes / generations if generations > 0 else 0.0)
    return x, y


def run(input: dict, t: Tracer) -> None:
    s = input["surface"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(41, 41, lambda x, y: fmath.log(1.0 + value(s, x, y)))
    t.legend("path", "Parent's trail")
    t.legend("frontier", "Circle of radius sigma")
    t.legend("rejected", "Worse child")
    t.legend("done", "Final parent")
    t.note("The colours show log(1 + f), lower is better")
    chart = t.plot("progress", ["value", "step size"], "generation", "log₁₀")
    evolve(plane, chart, t, s, input["start"], input["sigma"], input["grow"], input["generations"],
           Prng(input["seed"]))
