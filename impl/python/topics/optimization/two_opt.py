"""2-opt: improve a travelling-salesman tour by exchanging two of its edges, until no exchange helps."""

from algoviz import TracedPlane, TracedPlot, Tracer

# An exchange must save more than rounding error. Without this margin two tours of equal length
# could be exchanged for one another for ever.
MARGIN = 1e-9


def name(i: int) -> str:
    """City names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def square_root(value: float) -> float:
    """The square root by Newton's iteration.

    A tour's length is a sum of distances, so unlike most of geometry this needs real square roots.
    Newton's iteration is written out, with a fixed number of steps, so that all four languages of
    this site compute exactly the same lengths. In your own code, call the library's sqrt.
    """
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(40):
        root = (root + value / root) / 2.0
    return root


def distances(plane: TracedPlane, cities: int) -> list[list[float]]:
    """The straight-line distance between every two of the cities 0..cities-1, worked out once."""
    table = []
    for a in range(cities):
        row = []
        for b in range(cities):
            dx = plane.x(b) - plane.x(a)
            dy = plane.y(b) - plane.y(a)
            row.append(square_root(dx * dx + dy * dy))
        table.append(row)
    return table


def tour_length(tour: list[int], distance: list[list[float]]) -> float:
    """The length of the closed tour: every leg, and the leg from the last city back to the first."""
    total = 0.0
    for i in range(len(tour)):
        total += distance[tour[i]][tour[(i + 1) % len(tour)]]
    return total


def edge(plane: TracedPlane, a: int, b: int) -> list[tuple[float, float]]:
    """The two ends of the leg from a to b, for drawing it."""
    return [(plane.x(a), plane.y(a)), (plane.x(b), plane.y(b))]


def route(plane: TracedPlane, tour: list[int]) -> list[tuple[float, float]]:
    """Where the cities of the tour are, in the order they are visited."""
    return [(plane.x(city), plane.y(city)) for city in tour]


def record(chart: TracedPlot, t: Tracer, exchanges: int, length: float) -> None:
    """Add the tour's length after this many exchanges to the chart."""
    chart.add("length", exchanges, length)
    t.set("tour length", length)


def two_opt(
    plane: TracedPlane, chart: TracedPlot, t: Tracer, tour: list[int], distance: list[list[float]]
) -> list[int]:
    """Shorten the tour in place until no exchange of two edges shortens it further."""
    n = len(tour)
    exchanges = 0
    record(chart, t, exchanges, tour_length(tour, distance))
    sweep = 0
    improved = True
    while improved:
        improved = False
        sweep += 1
        t.set("sweep", sweep)
        for i in range(n - 2):
            plane.path("first edge", edge(plane, tour[i], tour[i + 1]), state="active")
            for j in range(i + 2, n):
                if i == 0 and j == n - 1:
                    continue  # these two edges meet at the first city: there is nothing to exchange
                a, b = tour[i], tour[i + 1]
                c, d = tour[j], tour[(j + 1) % n]
                plane.path("second edge", edge(plane, c, d), state="active")
                # Replace the edges a-b and c-d by a-c and b-d: is that shorter?
                saving = distance[a][b] + distance[c][d] - (distance[a][c] + distance[b][d])
                if saving > MARGIN:
                    # The exchange reverses the part of the tour from b to c.
                    tour[i + 1 : j + 1] = reversed(tour[i + 1 : j + 1])
                    improved = True
                    exchanges += 1
                    plane.path("tour", route(plane, tour), closed=True)
                    plane.path("first edge", edge(plane, a, c), state="active")
                    plane.path("second edge", edge(plane, b, d), state="active")
                    record(chart, t, exchanges, tour_length(tour, distance))
    t.note("A whole sweep found no exchange that shortens the tour: it is 2-optimal")
    plane.path("first edge", [])
    plane.path("second edge", [])
    plane.path("tour", route(plane, tour), closed=True, state="done")
    return tour


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    tour = [plane.add(x, y, name(i)) for i, (x, y) in enumerate(input["cities"])]  # in the order given
    plane.path("tour", route(plane, tour), closed=True)
    chart = t.plot("tour length", ["length"], "exchanges", "length")
    two_opt(plane, chart, t, tour, distances(plane, len(tour)))
