"""Cross-entropy method: sample from a Gaussian, keep the best samples, refit the Gaussian to them, repeat."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath

OUTLINE = 24  # corners of the polygon drawn for the Gaussian's outline


def height(hills: list[list[float]], x: float, y: float) -> float:
    """The landscape: a sum of smooth hills. Higher is better."""
    total = 0.0
    for cx, cy, tall, wide in hills:
        dx = x - cx
        dy = y - cy
        total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide))
    return total


def square_root(value: float) -> float:
    """The square root by Newton's iteration, written out so that all four languages get the same digits.

    Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
    spreads and radii met here. In your own code, call the library's sqrt.
    """
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(60):
        root = (root + value / root) / 2.0
    return root


def gaussian_pair(prng: Prng) -> tuple[float, float]:
    """Two independent standard normal numbers from two uniform ones (the Box-Muller transform)."""
    u = 1.0 - prng.next_double()  # in (0, 1], so its logarithm is finite
    v = prng.next_double()
    radius = square_root(-2.0 * fmath.log(u))
    angle = 2.0 * fmath.PI * v
    return radius * fmath.cos(angle), radius * fmath.sin(angle)


def outline(mx: float, my: float, sx: float, sy: float) -> list[tuple[float, float]]:
    """The ellipse two spreads out from the mean along each axis: most samples land inside it."""
    points = []
    for k in range(OUTLINE):
        angle = 2.0 * fmath.PI * k / OUTLINE
        points.append((mx + 2.0 * sx * fmath.cos(angle), my + 2.0 * sy * fmath.sin(angle)))
    return points


def best_first(values: list[float]) -> list[int]:
    """Sample numbers from the highest value to the lowest. Of equal values the earlier sample comes first."""
    order = list(range(len(values)))
    for i in range(1, len(order)):
        k = i
        while k > 0 and values[order[k]] > values[order[k - 1]]:
            order[k], order[k - 1] = order[k - 1], order[k]
            k -= 1
    return order


def cross_entropy(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, hills: list[list[float]], mean: tuple[float, float],
    spread: tuple[float, float], samples: int, elite: int, smoothing: float, generations: int, prng: Prng,
) -> tuple[float, float]:
    """Run the given number of generations. Return the final mean."""
    mx, my = mean
    sx, sy = spread
    centre = plane.add(mx, my, label="mean", shape="diamond")
    plane.path("two spreads", outline(mx, my, sx, sy), closed=True, state="frontier")
    population: list[int] = []

    for generation in range(1, generations + 1):
        t.set("generation", generation)
        plane.remove_all(population)
        # Sample a generation from the current Gaussian, kept on the map.
        population = []
        values = []
        for _ in range(samples):
            zx, zy = gaussian_pair(prng)
            x = min(max(mx + sx * zx, plane.x_min()), plane.x_max())
            y = min(max(my + sy * zy, plane.y_min()), plane.y_max())
            population.append(plane.add(x, y))
            values.append(height(hills, x, y))

        # Keep the elite: the best `elite` samples.
        order = best_first(values)
        chosen = order[:elite]
        plane.mark_all([population[i] for i in chosen], "done")
        plane.mark_all([population[i] for i in order[elite:]], "rejected")
        chart.add("best sample", generation, values[order[0]])

        # Refit: the mean and spread of the elite, blended with the old ones by the smoothing weight.
        sum_x = 0.0
        sum_y = 0.0
        for i in chosen:
            sum_x += plane.x(population[i])
            sum_y += plane.y(population[i])
        fit_x = sum_x / elite
        fit_y = sum_y / elite
        square_x = 0.0
        square_y = 0.0
        for i in chosen:
            dx = plane.x(population[i]) - fit_x
            dy = plane.y(population[i]) - fit_y
            square_x += dx * dx
            square_y += dy * dy
        mx = smoothing * fit_x + (1.0 - smoothing) * mx
        my = smoothing * fit_y + (1.0 - smoothing) * my
        sx = smoothing * square_root(square_x / elite) + (1.0 - smoothing) * sx
        sy = smoothing * square_root(square_y / elite) + (1.0 - smoothing) * sy
        plane.move(centre, mx, my)
        plane.path("two spreads", outline(mx, my, sx, sy), closed=True, state="frontier")
        t.set("spread x", sx)
        t.set("spread y", sy)
        chart.add("height at the mean", generation, height(hills, mx, my))

    plane.mark(centre, "path")
    return mx, my


def run(input: dict, t: Tracer) -> None:
    hills = input["hills"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(33, 33, lambda x, y: height(hills, x, y), relief=True)
    t.legend("done", "Elite")
    t.legend("rejected", "Not elite")
    t.legend("frontier", "Two spreads from the mean")
    chart = t.plot("progress", ["best sample", "height at the mean"], "generation", "height")
    cross_entropy(
        plane, chart, t, hills, (input["mean"][0], input["mean"][1]), (input["spread"][0], input["spread"][1]),
        input["samples"], input["elite"], input["smoothing"], input["generations"], Prng(input["seed"]),
    )
