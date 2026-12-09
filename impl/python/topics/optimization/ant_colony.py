"""Ant colony optimisation: ants build tours by chance, favouring short roads and roads on good tours."""

import math

from algoviz import Prng, TracedPlane, TracedPlot, Tracer


def road_lengths(xs: list[float], ys: list[float]) -> list[list[float]]:
    """The straight-line distance between every pair of cities."""
    n = len(xs)
    length = [[0.0] * n for _ in range(n)]
    for i in range(n):
        for j in range(n):
            dx = xs[i] - xs[j]
            dy = ys[i] - ys[j]
            length[i][j] = math.sqrt(dx * dx + dy * dy)
    return length


def power(base: float, exponent: int) -> float:
    """The base multiplied by itself `exponent` times. The exponents here are small whole numbers."""
    result = 1.0
    for _ in range(exponent):
        result *= base
    return result


def tour_length(length: list[list[float]], tour: list[int]) -> float:
    """The length of a round trip through the cities in the order given."""
    total = 0.0
    for k in range(len(tour)):
        total += length[tour[k]][tour[(k + 1) % len(tour)]]
    return total


def route(xs: list[float], ys: list[float], tour: list[int]) -> list[tuple[float, float]]:
    """The positions of a tour's cities, in the order it visits them."""
    return [(xs[city], ys[city]) for city in tour]


def build_tour(
    plane: TracedPlane, cities: list[int], length: list[list[float]], pheromone: list[list[float]],
    alpha: int, beta: int, prng: Prng,
) -> list[int]:
    """One ant's tour: from a random city, keep choosing the next city by chance, weighted by appeal."""
    n = len(cities)
    current = prng.next_int(n)
    visited = [False] * n
    visited[current] = True
    tour = [current]
    plane.mark(cities[current], "active")
    plane.path("ant tour", [(plane.x(cities[current]), plane.y(cities[current]))], state="frontier")

    while len(tour) < n:
        # The appeal of a road is the strength of its trail to the power alpha
        # times its nearness (one over its length) to the power beta.
        appeal = [0.0] * n
        total = 0.0
        for city in range(n):
            if not visited[city]:
                trail = power(pheromone[current][city], alpha)
                nearness = power(1.0 / length[current][city], beta)
                appeal[city] = trail * nearness
                total += appeal[city]

        # Spin a wheel on which every city still to visit has a slice as wide as its appeal.
        spin = prng.next_double() * total
        chosen = -1
        for city in range(n):
            if not visited[city]:
                chosen = city
                spin -= appeal[city]
                if spin < 0.0:
                    break

        visited[chosen] = True
        tour.append(chosen)
        current = chosen
        plane.mark(cities[current], "active")
        plane.extend("ant tour", plane.x(cities[current]), plane.y(cities[current]))

    plane.mark_all(cities, "idle")
    return tour


def trail_near(xs: list[float], ys: list[float], pheromone: list[list[float]], x: float, y: float) -> float:
    """For the picture only: the strongest trail that passes near a position, fading away from its road."""
    reach = 0.045  # how far from a road its trail is still drawn
    strongest = 0.0
    n = len(xs)
    for i in range(n):
        for j in range(i + 1, n):
            # How far along the road from i to j is the place on it nearest to (x, y)?
            road_x = xs[j] - xs[i]
            road_y = ys[j] - ys[i]
            along = ((x - xs[i]) * road_x + (y - ys[i]) * road_y) / (road_x * road_x + road_y * road_y)
            if along < 0.0:
                along = 0.0
            if along > 1.0:
                along = 1.0
            dx = x - (xs[i] + along * road_x)
            dy = y - (ys[i] + along * road_y)
            shown = pheromone[i][j] * (1.0 - (dx * dx + dy * dy) / (reach * reach))
            if shown > strongest:
                strongest = shown
    return math.floor(strongest * 100.0) / 100.0  # hundredths are plenty for a picture


def ant_colony(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, cities: list[int], ants: int, iterations: int,
    alpha: int, beta: int, evaporation: float, deposit: float, prng: Prng,
) -> tuple[list[int], float]:
    """Return the shortest tour any ant found, and its length. The cities must all be in different places."""
    n = len(cities)
    xs = [plane.x(city) for city in cities]
    ys = [plane.y(city) for city in cities]
    length = road_lengths(xs, ys)
    pheromone = [[1.0] * n for _ in range(n)]  # every road starts with the same trail
    plane.set_field(49, 49, lambda x, y: trail_near(xs, ys, pheromone, x, y))
    best_tour: list[int] = []
    best_length = 0.0

    for iteration in range(1, iterations + 1):
        t.set("iteration", iteration)
        tours = []
        lengths = []
        total = 0.0
        for _ in range(ants):
            if iteration > 1:
                t.pause()  # after the first iteration only the finished tour is shown
            tour = build_tour(plane, cities, length, pheromone, alpha, beta, prng)
            t.resume()
            travelled = tour_length(length, tour)
            plane.path("ant tour", route(xs, ys, tour), closed=True, state="frontier")
            t.set("tour length", travelled)
            if not best_tour or travelled < best_length:
                best_tour = tour
                best_length = travelled
                plane.path("best tour", route(xs, ys, tour), closed=True, state="path")
                t.set("best length", best_length)
            tours.append(tour)
            lengths.append(travelled)
            total += travelled

        # Every trail fades a little, then each ant strengthens the roads of its own tour:
        # the shorter the tour, the more it lays down.
        kept = 1.0 - evaporation
        for i in range(n):
            for j in range(n):
                pheromone[i][j] *= kept
        for tour, travelled in zip(tours, lengths):
            for k in range(n):
                a = tour[k]
                b = tour[(k + 1) % n]
                pheromone[a][b] += deposit / travelled
                pheromone[b][a] = pheromone[a][b]
        plane.set_field(49, 49, lambda x, y: trail_near(xs, ys, pheromone, x, y))
        chart.add("best", iteration, best_length)
        chart.add("mean", iteration, total / ants)
        if iteration == 1 and iterations > 1:
            t.note("That iteration showed every choice. From here on each ant's finished tour is drawn in one step")

    plane.path("ant tour", [])
    return best_tour, best_length


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("map", input["plane"])
    cities = [plane.add(city["x"], city["y"], label=city["label"]) for city in input["cities"]]
    chart = t.plot("length", ["best", "mean"], "iteration", "tour length")
    ant_colony(
        plane, chart, t, cities, input["ants"], input["iterations"], input["alpha"], input["beta"],
        input["evaporation"], input["deposit"], Prng(input["seed"]),
    )
