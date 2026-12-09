"""Metropolis-Hastings: draw samples from a distribution known only up to a constant, by a random walk that accepts or rejects each step.

From the current point x, propose a point x' a random step away. If the target density is higher there,
move. If it is lower, move only with probability density(x') / density(x), and otherwise stay at x and count
x again. The constant that would make the density integrate to 1 cancels in that ratio, so it is never
needed. In the long run the walk spends time in each region in proportion to the density there, so a
histogram of the points it visits takes the target's shape.
"""

from algoviz import Prng, TracedArray, TracedPlane, TracedPlot, Tracer, fmath


def density(bumps: list[list[float]], x: float) -> float:
    """The target, up to a constant: a sum of bell curves, each given as [centre, width, height]."""
    total = 0.0
    for centre, width, height in bumps:
        d = (x - centre) / width
        total += height * fmath.exp(-0.5 * d * d)
    return total


def bin_of(plane: TracedPlane, bins: int, x: float) -> int:
    """The histogram bar that x falls in, or -1 if it is off the chart."""
    if x < plane.x_min() or x >= plane.x_max():
        return -1
    return min(int((x - plane.x_min()) / (plane.x_max() - plane.x_min()) * bins), bins - 1)


def sample(bumps: list[list[float]], plane: TracedPlane, histogram: TracedArray, chart: TracedPlot, t: Tracer,
           start: float, step_size: float, steps: int, shown: int, every: int, prng: Prng) -> None:
    """Run the chain for `steps` steps. The first `shown` are drawn one by one, then a summary every `every` steps."""
    bins = histogram.size()
    counts = [0] * bins
    x = start
    p = density(bumps, x)
    current = plane.add(x, p, "x", "diamond")
    proposal = plane.add(x, p, "proposal")
    flagged = False  # whether the proposal is drawn as rejected
    accepted = 0
    for k in range(1, steps + 1):
        # Propose: a random step from a bell curve centred on x, as likely in one direction as the other.
        candidate = x + prng.next_gaussian() * step_size
        q = density(bumps, candidate)
        if flagged:
            plane.mark(proposal, "idle")
            flagged = False
        plane.move(proposal, candidate, q)
        # Accept if q >= p, and otherwise with probability q / p: written u * p < q, it needs no division.
        u = prng.next_double()
        if u * p < q:
            x = candidate
            p = q
            accepted += 1
            plane.move(current, x, p)
        else:
            plane.mark(proposal, "rejected")
            flagged = True
        # Either way the chain is now at x, and x is counted once more.
        b = bin_of(plane, bins, x)
        if b >= 0:
            counts[b] += 1
            if k <= shown:
                histogram.set(b, counts[b])
        if k == shown:
            plane.remove(proposal)
            t.note("From here on the chain runs unseen; the histogram is redrawn every few steps")
        if k >= shown and (k % every == 0 or k == shown or k == steps):
            t.resume()
            for i in range(bins):
                if histogram.peek(i) != counts[i]:
                    histogram.set(i, counts[i])
            if k > shown:
                plane.move(current, x, p)
            t.set("step", k)
            t.set("accepted %", accepted * 100 // k)
            chart.add("acceptance", k, accepted / k)
        if k >= shown:
            t.pause()  # the chain goes on, but its steps are no longer recorded
    t.resume()


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Rejected proposal")
    plane = t.plane("target", input["plane"])
    bumps = input["bumps"]
    # Draw the target density as a curve.
    curve = []
    for i in range(61):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * i / 60
        curve.append((x, density(bumps, x)))
    plane.path("density", curve)
    histogram = t.array("histogram", [0] * input["bins"])
    chart = t.plot("acceptance", ["acceptance"], "step", "fraction accepted")
    sample(bumps, plane, histogram, chart, t, input["start"], input["step_size"], input["steps"], input["shown"],
           input["every"], Prng(input["seed"]))
