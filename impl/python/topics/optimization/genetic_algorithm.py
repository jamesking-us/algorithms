"""A genetic algorithm: breed a population of candidate answers towards the top of a landscape."""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath


def height(hills: list[list[float]], x: float, y: float) -> float:
    """The landscape: a sum of smooth hills. This is the fitness the algorithm tries to raise."""
    total = 0.0
    for cx, cy, tall, wide in hills:
        dx = x - cx
        dy = y - cy
        total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide))
    return total


def fittest(fitness: list[float]) -> int:
    """The index of the largest fitness; the earliest one if several are equal."""
    best = 0
    for i in range(1, len(fitness)):
        if fitness[i] > fitness[best]:
            best = i
    return best


def tournament(plane: TracedPlane, prng: Prng, population: list[int], fitness: list[float]) -> int:
    """Selection: pick two individuals at random and return the fitter one."""
    a = prng.next_int(len(population))
    b = prng.next_int(len(population))
    plane.pair(population[a], population[b])
    winner = a if fitness[a] >= fitness[b] else b
    plane.mark(population[winner], "active")
    return winner


def mutate(prng: Prng, gene: float, rate: float, spread: float, low: float, high: float) -> float:
    """Mutation: now and then, nudge a gene by a random amount. The result stays within bounds."""
    if prng.next_double() < rate:
        gene += prng.next_gaussian() * spread
    return min(max(gene, low), high)


def record(chart: TracedPlot, t: Tracer, generation: int, fitness: list[float]) -> None:
    """Add this generation's best and mean fitness to the chart."""
    total = 0.0
    for value in fitness:
        total += value
    best = fitness[fittest(fitness)]
    chart.add("best", generation, best)
    chart.add("mean", generation, total / len(fitness))
    t.set("best fitness", best)


def genetic_algorithm(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, hills: list[list[float]],
    size: int, generations: int, rate: float, spread: float, prng: Prng,
) -> tuple[float, float]:
    """Return the best position found. An individual's two genes are its x and y."""
    population = []
    fitness = []
    for _ in range(size):
        x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min())
        y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min())
        individual = plane.add(x, y)
        plane.probe(individual)
        population.append(individual)
        fitness.append(height(hills, x, y))
    record(chart, t, 0, fitness)

    for generation in range(1, generations + 1):
        t.set("generation", generation)
        # Elitism: the best individual passes to the next generation unchanged.
        elite = fittest(fitness)
        child = plane.add(plane.x(population[elite]), plane.y(population[elite]))
        plane.mark(child, "frontier")
        children = [child]
        child_fitness = [fitness[elite]]

        while len(children) < size:
            first = tournament(plane, prng, population, fitness)
            second = tournament(plane, prng, population, fitness)
            # Crossover: each gene comes from one parent or the other.
            x_parent = first if prng.next_int(2) == 0 else second
            y_parent = first if prng.next_int(2) == 0 else second
            x = plane.x(population[x_parent])
            y = plane.y(population[y_parent])
            child = plane.add(x, y)
            plane.mark(child, "frontier")
            mutated_x = mutate(prng, x, rate, spread, plane.x_min(), plane.x_max())
            mutated_y = mutate(prng, y, rate, spread, plane.y_min(), plane.y_max())
            if mutated_x != x or mutated_y != y:
                plane.move(child, mutated_x, mutated_y)
            plane.probe(child)
            children.append(child)
            child_fitness.append(height(hills, mutated_x, mutated_y))
            plane.mark(population[first], "idle")
            plane.mark(population[second], "idle")

        # The children replace their parents.
        plane.remove_all(population)
        plane.mark_all(children, "idle")
        population = children
        fitness = child_fitness
        record(chart, t, generation, fitness)

    best = fittest(fitness)
    plane.mark(population[best], "path")
    return plane.x(population[best]), plane.y(population[best])


def run(input: dict, t: Tracer) -> None:
    hills = input["hills"]
    plane = t.plane("landscape", input["plane"])
    plane.set_field(33, 33, lambda x, y: height(hills, x, y), relief=True)
    chart = t.plot("fitness", ["best", "mean"], "generation", "fitness")
    genetic_algorithm(
        plane, chart, t, hills, input["population"], input["generations"],
        input["mutation_rate"], input["mutation_spread"], Prng(input["seed"]),
    )
