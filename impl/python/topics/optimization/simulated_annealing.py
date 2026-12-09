"""Simulated annealing: a random walk that always accepts a rise and, while hot, often accepts a drop."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath


def height(hills: list[list[float]], x: float, y: float) -> float:
    """The landscape: a sum of smooth hills. This is what the walker tries to raise."""
    total = 0.0
    for cx, cy, tall, wide in hills:
        dx = x - cx
        dy = y - cy
        total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide))
    return total


def simulated_annealing(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, hills: list[list[float]], start: tuple[float, float],
    spread: float, temperature: float, cooling: float, steps: int, prng: Prng,
) -> tuple[float, float]:
    """Walk for `steps` proposals, cooling after each one. Return the highest position visited."""
    x, y = start
    here = height(hills, x, y)
    walker = plane.add(x, y, label="walker")
    plane.probe(walker)
    plane.path("trail", [(x, y)])
    best_x, best_y, best_height = x, y, here
    t.set("best height", best_height)
    chart.add("height", 0, here)
    chart.add("heat", 0, temperature)
    drops = 0

    for step in range(1, steps + 1):
        # Propose a random position near the walker, kept on the map.
        new_x = min(max(x + prng.next_gaussian() * spread, plane.x_min()), plane.x_max())
        new_y = min(max(y + prng.next_gaussian() * spread, plane.y_min()), plane.y_max())
        proposal = plane.add(new_x, new_y, label="proposal")
        plane.probe(proposal)
        there = height(hills, new_x, new_y)

        # A rise is always accepted. A drop is accepted with a probability that shrinks
        # as the drop gets deeper and as the temperature falls.
        accepted = there >= here
        if not accepted and prng.next_double() < fmath.exp(-(here - there) / temperature):
            accepted = True
            drops += 1
            t.set("drops accepted", drops)
        if accepted:
            x, y, here = new_x, new_y, there
            plane.move(walker, x, y)
            plane.extend("trail", x, y)
        else:
            plane.mark(proposal, "rejected")
        plane.remove(proposal)

        if here > best_height:
            best_x, best_y, best_height = x, y, here
            t.set("best height", best_height)
        temperature = temperature * cooling
        chart.add("height", step, here)
        chart.add("heat", step, temperature)

    # The answer is the best position seen, which need not be where the walker stopped.
    if here < best_height:
        t.note("Return to the best position seen")
        plane.move(walker, best_x, best_y)
    plane.mark(walker, "path")
    return best_x, best_y


def run(input: dict, t: Tracer) -> None:
    hills = input["hills"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(33, 33, lambda x, y: height(hills, x, y), relief=True)
    chart = t.plot("progress", ["height", "heat"], "step", None)
    simulated_annealing(
        plane, chart, t, hills, (input["start"][0], input["start"][1]), input["spread"], input["temperature"],
        input["cooling"], input["steps"], Prng(input["seed"]),
    )
