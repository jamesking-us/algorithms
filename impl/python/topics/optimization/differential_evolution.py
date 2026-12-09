"""Differential evolution (DE/rand/1/bin): move a population downhill by the differences between members."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath

# A surface is [cx, cy, a, b, ripple, frequency]. With dx and dy measured from (cx, cy),
# f = a·dx² + b·dy² + ripple·(2 − cos(frequency·dx) − cos(frequency·dy)).
# It is a bowl with its lowest point, 0, at (cx, cy); a positive ripple adds a grid of dips to it.
Surface = list[float]


def value(surface: Surface, x: float, y: float) -> float:
    """The function to minimise. Lower is better."""
    cx, cy, a, b, ripple, frequency = surface
    dx = x - cx
    dy = y - cy
    bowl = a * dx * dx + b * dy * dy
    dips = 2.0 - fmath.cos(frequency * dx) - fmath.cos(frequency * dy)
    return bowl + ripple * dips


def pick_donors(prng: Prng, size: int, target: int) -> tuple[int, int, int]:
    """Three different members of the population, none of them the target."""
    donors: list[int] = []
    while len(donors) < 3:
        candidate = prng.next_int(size)
        if candidate != target and candidate not in donors:
            donors.append(candidate)
    return donors[0], donors[1], donors[2]


def lowest(values: list[float]) -> int:
    """The index of the smallest value; the earliest one if several are equal."""
    best = 0
    for i in range(1, len(values)):
        if values[i] < values[best]:
            best = i
    return best


def record(chart: TracedPlot, t: Tracer, generation: int, values: list[float]) -> None:
    """Add this generation's best and mean value to the chart."""
    total = 0.0
    for v in values:
        total += v
    best = values[lowest(values)]
    chart.add("best", generation, best)
    chart.add("mean", generation, total / len(values))
    t.set("best value", best)


def differential_evolution(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, surface: Surface,
    size: int, generations: int, weight: float, crossover: float, detailed: int, prng: Prng,
) -> tuple[float, float]:
    """Return the best position found. The population needs at least four members.

    A member that is replaced moves at once, so later trials in the same generation already use it.
    The first `detailed` generations are traced step by step; after that only the moves are.
    """
    members = []
    values = []
    for _ in range(size):
        x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min())
        y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min())
        member = plane.add(x, y)
        plane.probe(member)
        members.append(member)
        values.append(value(surface, x, y))
    record(chart, t, 0, values)

    for generation in range(1, generations + 1):
        t.set("generation", generation)
        for target in range(size):
            if generation > detailed:
                t.pause()  # the steps below still happen, but are no longer recorded
            plane.mark(members[target], "active")
            base, first, second = pick_donors(prng, size, target)

            # Mutation: start from one donor and add a scaled copy of the step between the other two.
            base_x = plane.x(members[base])
            base_y = plane.y(members[base])
            first_x = plane.x(members[first])
            first_y = plane.y(members[first])
            second_x = plane.x(members[second])
            second_y = plane.y(members[second])
            mutant_x = base_x + weight * (first_x - second_x)
            mutant_y = base_y + weight * (first_y - second_y)
            plane.path("difference", [(second_x, second_y), (first_x, first_y)])
            plane.path("mutation", [(base_x, base_y), (mutant_x, mutant_y)], state="active")

            # Crossover: the trial takes each coordinate from the mutant with probability
            # `crossover`, and otherwise from the target. One coordinate, chosen at random,
            # always comes from the mutant, so the trial is never a copy of the target.
            forced = prng.next_int(2)
            chance_x = prng.next_double()
            chance_y = prng.next_double()
            trial_x = mutant_x if forced == 0 or chance_x < crossover else plane.x(members[target])
            trial_y = mutant_y if forced == 1 or chance_y < crossover else plane.y(members[target])
            # A trial that would leave the map is held at its edge.
            trial_x = min(max(trial_x, plane.x_min()), plane.x_max())
            trial_y = min(max(trial_y, plane.y_min()), plane.y_max())
            trial = plane.add(trial_x, trial_y, label="trial")
            plane.probe(trial)
            trial_value = value(surface, trial_x, trial_y)
            plane.remove(trial)
            plane.mark(members[target], "idle")
            t.resume()

            # Selection: the target moves to the trial's position if that is at least as good.
            if trial_value <= values[target]:
                plane.move(members[target], trial_x, trial_y)
                values[target] = trial_value

        if generation == min(detailed, generations):
            plane.path("difference", [])
            plane.path("mutation", [])
            if generations > detailed:
                t.note("Later generations repeat these steps. From here on only the members that move are shown")
        record(chart, t, generation, values)

    best = lowest(values)
    plane.mark(members[best], "path")
    return plane.x(members[best]), plane.y(members[best])


def run(input: dict, t: Tracer) -> None:
    surface = input["surface"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(41, 41, lambda x, y: value(surface, x, y))
    t.note("Lower is better: the population is looking for the lowest ground")
    chart = t.plot("value", ["best", "mean"], "generation", "value")
    differential_evolution(
        plane, chart, t, surface, input["population"], input["generations"],
        input["weight"], input["crossover"], input["detailed_generations"], Prng(input["seed"]),
    )
