"""Warm-up and learning-rate schedules: the same optimiser and the same peak rate, with the rate changed over time.

Gradient descent with momentum walks down a valley whose walls are steep where the walk starts and gentle
near the bottom. Every slope it measures has noise added, as a slope measured on a small batch of data has.
Each schedule is run from the same start with the same noise: constant, warm-up (the rate climbs from zero),
warm-up then cosine decay (it then falls back to zero), and step decay (it is cut at fixed steps).
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath

# A surface is [cx, cy, a, b, q]. With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴:
# a long valley along x whose walls (the dy⁴ term) get steeper the further out you are.
Surface = list[float]

# The trail of each schedule is drawn in the colour its line has on the charts.
TRAIL_COLOURS = ["tree", "active", "done", "pivot"]


def value(surface: Surface, x: float, y: float) -> float:
    """The function to minimise. Lower is better."""
    cx, cy, a, b, q = surface
    dx = x - cx
    dy = y - cy
    return a * dx * dx + b * dy * dy + q * dy * dy * dy * dy


def gradient(surface: Surface, x: float, y: float) -> tuple[float, float]:
    """The slope at a position: how fast the value rises along x and along y."""
    cx, cy, a, b, q = surface
    dx = x - cx
    dy = y - cy
    return 2.0 * a * dx, 2.0 * b * dy + 4.0 * q * dy * dy * dy


def rate_at(schedule: str, step: int, steps: int, peak: float, warmup: int) -> float:
    """The learning rate a schedule gives at a step (steps are numbered from 1)."""
    if schedule == "constant":
        return peak
    if schedule == "step decay":
        # Cut to 30% at one third of the run and again at two thirds.
        if 3 * step > 2 * steps:
            return peak * 0.09
        if 3 * step > steps:
            return peak * 0.3
        return peak
    if step <= warmup:
        return peak * step / warmup  # climbing in equal steps to the peak
    if schedule == "warm-up":
        return peak
    # "warm-up + cosine": half a cosine wave from the peak down to zero at the last step.
    progress = (step - warmup) / (steps - warmup)
    return peak * 0.5 * (1.0 + fmath.cos(fmath.PI * progress))


def is_drawn(schedule: str, step: int, steps: int, peak: float, warmup: int, every: int) -> bool:
    """Whether a step's rate goes on the chart: the first and last steps, both ends of every flat stretch,
    a peak, and every `every`-th step of a slope. That is enough to draw each schedule's true shape."""
    if step == 1 or step == steps:
        return True
    here = rate_at(schedule, step, steps, peak, warmup)
    before = rate_at(schedule, step - 1, steps, peak, warmup)
    after = rate_at(schedule, step + 1, steps, peak, warmup)
    if here == before and here == after:
        return False
    if here == before or here == after:
        return True
    if here > before and here > after:
        return True
    return step % every == 0


class Walker:
    """One run of gradient descent with momentum."""

    def __init__(self, x: float, y: float, momentum: float) -> None:
        self.x = x
        self.y = y
        self.vx = 0.0
        self.vy = 0.0
        self.momentum = momentum

    def step(self, gx: float, gy: float, rate: float, plane: TracedPlane) -> None:
        self.vx = self.momentum * self.vx - rate * gx
        self.vy = self.momentum * self.vy - rate * gy
        # A step that would leave the map stops at its edge.
        self.x = clamp(self.x + self.vx, plane.x_min(), plane.x_max())
        self.y = clamp(self.y + self.vy, plane.y_min(), plane.y_max())


def clamp(value: float, low: float, high: float) -> float:
    return low if value < low else high if value > high else value


def per_mille(x: float) -> int:
    """A value in thousandths, rounded, so that small values can be read."""
    return int(x * 1000.0 + 0.5)


def run(input: dict, t: Tracer) -> None:
    surface = input["surface"]
    schedules = input["schedules"]
    steps = input["steps"]
    peak = input["peak"]
    warmup = input["warmup"]
    every = input["every"]
    prng = Prng(input["seed"])
    # The same noise for every schedule: one pair of numbers per step.
    noise = []
    for _ in range(steps):
        nx = prng.next_gaussian()
        ny = prng.next_gaussian()
        noise.append((input["noise"] * nx, input["noise"] * ny))

    plane = t.plane("valley", input["plane"])
    plane.set_field(33, 33, lambda x, y: value(surface, x, y))
    rates = t.plot("rate", schedules, "step", "learning rate")
    t.set("peak rate", peak)
    # What each schedule will do to the rate, drawn in full before any walk starts.
    for name in schedules:
        for step in range(1, steps + 1):
            if is_drawn(name, step, steps, peak, warmup, every):
                rates.add(name, step, rate_at(name, step, steps, peak, warmup))
    chart = t.plot("value", schedules, "step", "value")

    count = len(schedules)
    walkers = []
    points = []
    for k in range(count):
        walker = Walker(input["start"][0], input["start"][1], input["momentum"])
        point = plane.add(walker.x, walker.y, schedules[k])
        plane.group(point, k)
        plane.path(schedules[k], [(walker.x, walker.y)], False, TRAIL_COLOURS[k % 4])
        chart.add(schedules[k], 0, value(surface, walker.x, walker.y))
        walkers.append(walker)
        points.append(point)

    tail = steps // 5 if steps >= 5 else 1  # the last fifth of the run, where a good schedule has settled
    tail_total = [0.0] * count
    worst = [0.0] * count  # the highest value each run reaches after the start
    for step in range(1, steps + 1):
        shown = step % every == 0 or step == steps
        if shown:
            t.set("step", step)
        for k in range(count):
            walker = walkers[k]
            rate = rate_at(schedules[k], step, steps, peak, warmup)
            gx, gy = gradient(surface, walker.x, walker.y)
            walker.step(gx + noise[step - 1][0], gy + noise[step - 1][1], rate, plane)
            height = value(surface, walker.x, walker.y)
            if height > worst[k]:
                worst[k] = height
            if step > steps - tail:
                tail_total[k] += height
            if shown:
                plane.move(points[k], walker.x, walker.y)
                plane.extend(schedules[k], walker.x, walker.y)
                chart.add(schedules[k], step, height)

    start_height = value(surface, input["start"][0], input["start"][1])
    for k in range(count):
        t.set(schedules[k] + ": highest value x 1000", per_mille(worst[k]))
        t.set(schedules[k] + ": mean value at the end x 1000", per_mille(tail_total[k] / tail))
    # A run is "thrown" if it ever climbs to more than twice the value it started at.
    threw = []
    kept = []
    explained = True  # whether every thrown run started at the peak rate and every other run started below it
    for k in range(count):
        at_peak = rate_at(schedules[k], 1, steps, peak, warmup) == peak
        if worst[k] > 2.0 * start_height:
            threw.append(schedules[k])
            explained = explained and at_peak
        else:
            kept.append(schedules[k])
            explained = explained and not at_peak
    if len(threw) > 0 and len(kept) > 0 and explained:
        t.note(f"Starting at the peak rate, the first steps overshoot the steep walls ({', '.join(threw)}); starting small, they do not ({', '.join(kept)})")
    elif len(threw) > 0 and len(kept) > 0:
        t.note(f"Thrown to more than twice the starting value: {', '.join(threw)}. Not thrown: {', '.join(kept)}")
    elif len(threw) > 0:
        t.note("Every run here is thrown to more than twice its starting value")
    else:
        t.note("No run is thrown above twice its starting value")
    best = 0
    for k in range(count):
        if tail_total[k] < tail_total[best]:
            best = k
    if count > 1:
        t.note(f"Over the last {tail} steps, {schedules[best]} stays lowest: {per_mille(tail_total[best] / tail)} thousandths on average")
