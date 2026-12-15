"""Time horizon: every task has a length (how long it takes a skilled person, in minutes) and an outcome
(the system passed or failed). Fit a logistic curve of success against the logarithm of the length by
gradient descent, and read off the length at which the curve crosses 50 percent: the system's 50% time
horizon."""

from algoviz import TracedPlane, TracedPlot, Tracer, fmath

LN2 = 0.6931471805599453
EPOCHS = 300
RATE = 0.5
STATE = ["target", "frontier"]  # how the first and the second system's curves are drawn


def doublings(minutes: float) -> float:
    """The length on a log scale: log2 of the minutes, so one unit is a doubling."""
    return fmath.log(minutes) / LN2


def log_loss(xs: list[float], passed: list[int], centre: float, bias: float, slope: float) -> float:
    """The average of -log(probability the curve gave to what happened)."""
    total = 0.0
    for i in range(len(xs)):
        z = bias + slope * (xs[i] - centre)
        margin = z if passed[i] == 1 else -z
        total += fmath.log(1.0 + fmath.exp(-margin))
    return total / len(xs)


def curve(plane: TracedPlane, centre: float, bias: float, slope: float) -> list[tuple[float, float]]:
    """The fitted probability of success, sampled across the plane."""
    points = []
    for k in range(33):
        x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / 32
        points.append((x, fmath.sigmoid(bias + slope * (x - centre))))
    return points


def fit(name: str, state: str, xs: list[float], passed: list[int], plane: TracedPlane,
        chart: TracedPlot) -> tuple[float, float, float]:
    """Gradient descent on the log loss of p(pass) = sigmoid(bias + slope * (x - centre)), where x is the
    log length and centre is the mean of the xs. Return centre, bias and slope."""
    n = len(xs)
    centre = 0.0
    for x in xs:
        centre += x
    centre /= n
    bias = 0.0
    slope = 0.0
    chart.add(name, 0, log_loss(xs, passed, centre, bias, slope))
    for epoch in range(1, EPOCHS + 1):
        grad_bias = 0.0
        grad_slope = 0.0
        for i in range(n):
            error = fmath.sigmoid(bias + slope * (xs[i] - centre)) - passed[i]
            grad_bias += error
            grad_slope += error * (xs[i] - centre)
        bias -= RATE * grad_bias / n
        slope -= RATE * grad_slope / n
        if epoch <= 10 or epoch % 10 == 0:  # every early step, then every tenth
            plane.path(name, curve(plane, centre, bias, slope), False, state)
            chart.add(name, epoch, log_loss(xs, passed, centre, bias, slope))
    return centre, bias, slope


def horizon(centre: float, bias: float, slope: float) -> float | None:
    """The log length at which the fitted curve crosses one half, or None if success does not fall with
    length."""
    if slope >= 0.0:
        return None
    return centre - bias / slope


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("tasks", input["plane"])
    plane.path("50%", [(plane.x_min(), 0.5), (plane.x_max(), 0.5)])
    systems = input["systems"]
    chart = t.plot("log loss", [system["name"] for system in systems], "epoch", "log loss")
    for s, system in enumerate(systems):
        name = system["name"]
        t.legend(STATE[s], name)
        xs = []
        passed = []
        for minutes, outcome in system["tasks"]:
            x = doublings(float(minutes))
            # Passes sit along the top and fails along the bottom; the second system a little inside.
            point = plane.add(x, (1.0 - 0.06 * s) if outcome == 1 else 0.06 * s)
            plane.mark(point, STATE[s])
            xs.append(x)
            passed.append(outcome)
        centre, bias, slope = fit(name, STATE[s], xs, passed, plane, chart)
        crossing = horizon(centre, bias, slope)
        shortest = min(xs)
        longest = max(xs)
        if crossing is None or crossing > longest + 6.0 or crossing < shortest - 6.0:
            t.note(f"{name}: the fitted curve does not cross 50% anywhere near these task lengths, "
                   "so they give no horizon")
            continue
        minutes = int(fmath.exp(crossing * LN2) + 0.5)
        if plane.x_min() <= crossing <= plane.x_max():
            marker = plane.add(crossing, 0.5, f"{name}: {minutes} min", "diamond")
            plane.mark(marker, STATE[s])
        t.set(f"horizon of {name} (minutes)", minutes)
        if crossing > longest:
            t.note(f"{name}: the curve crosses 50% at about {minutes} minutes, beyond the longest task tried. "
                   "That is an extrapolation: the suite needs longer tasks to pin it down")
        elif crossing < shortest:
            t.note(f"{name}: the curve crosses 50% at about {minutes} minutes, below the shortest task tried. "
                   "That is an extrapolation: the suite needs shorter tasks to pin it down")
        else:
            t.note(f"{name}: the curve crosses 50% at about {minutes} minutes, its 50% time horizon")
