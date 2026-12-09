"""Held-Karp: the shortest round trip through every city, by dynamic programming over sets of cities."""

from algoviz import TracedGraph, Tracer


def count_cities(subset: int) -> int:
    """How many cities are in a subset. Bit k of a subset is set when city k is in it."""
    count = 0
    while subset > 0:
        count += subset & 1
        subset >>= 1
    return count


def road(g: TracedGraph, u: int, v: int) -> int:
    """The length of the road from city u to city v."""
    return int(g.weight(u, v))


def set_label(g: TracedGraph, subset: int) -> str:
    """A short name for a set of cities: their labels run together.

    A set of more than three cities is named by the cities it leaves out, after a minus
    sign, or is called "all" if it leaves out none: longer names would not fit over a column.
    """
    inside = ""
    outside = ""
    for city in range(1, g.size()):
        if subset & (1 << city):
            inside += g.label(city)
        else:
            outside += g.label(city)
    if count_cities(subset) <= 3:
        return inside
    return "-" + outside if outside else "all"


def held_karp(g: TracedGraph, t: Tracer) -> tuple[int, list[int]]:
    """Return the length of a shortest tour that starts and ends at city 0, and the tour itself.

    Every pair of cities must be joined by a road, and there must be at least two cities.
    """
    n = g.size()
    # Every non-empty set of cities that leaves out the start, smallest sets first.
    subsets = []
    column_of = [0] * (1 << n)
    for size in range(1, n):
        for subset in range(2, 1 << n, 2):
            if count_cities(subset) == size:
                column_of[subset] = len(subsets)
                subsets.append(subset)

    # The cell for city j and set S holds the length of the shortest path that starts at
    # city 0, visits every city of S and no other, and ends at j, which is in S.
    # City j has row j - 1; the sets are the columns.
    row_labels = [g.label(city) for city in range(1, n)]
    col_labels = [set_label(g, subset) for subset in subsets]
    cost = t.table("cost", row_labels, col_labels)

    quiet = False  # with six cities or more, the candidates for the larger sets are not shown
    for subset in subsets:
        if n > 5 and count_cities(subset) == 3 and not quiet:
            quiet = True
            t.note("Larger sets are filled in the same way. From here on only the result in each cell is shown")
        for last in range(1, n):
            if not subset & (1 << last):
                continue
            rest = subset ^ (1 << last)  # the cities visited before the last one
            if rest == 0:
                g.inspect(0, last)
                cost.set(last - 1, column_of[subset], road(g, 0, last))  # straight from the start
                continue
            if quiet:
                t.pause()
            shortest = -1
            for before in range(1, n):
                if rest & (1 << before):
                    so_far = cost.get(before - 1, column_of[rest])
                    g.inspect(before, last)
                    candidate = so_far + road(g, before, last)
                    if shortest < 0 or candidate < shortest:
                        shortest = candidate
            t.resume()
            cost.set(last - 1, column_of[subset], shortest)

    # Close the tour: from the last city of a path through all of them, go back to the start.
    everything = subsets[-1]
    best_length = -1
    best_last = 0
    for last in range(1, n):
        so_far = cost.get(last - 1, column_of[everything])
        g.inspect(last, 0)
        candidate = so_far + road(g, last, 0)
        if best_length < 0 or candidate < best_length:
            best_length = candidate
            best_last = last
    t.set("tour length", best_length)

    # Walk back through the table. Each cell on the way was built from one cell of the set
    # without its last city: the first one that gives exactly the cell's value.
    tour = [0] * (n + 1)
    g.mark_edge(best_last, 0, "path")
    subset = everything
    last = best_last
    for position in range(n - 1, 0, -1):
        tour[position] = last
        cost.mark(last - 1, column_of[subset], "path")
        rest = subset ^ (1 << last)
        previous = 0  # the start, unless a city of the rest leads here
        for before in range(1, n):
            if rest & (1 << before):
                through = cost.value(before - 1, column_of[rest]) + road(g, before, last)
                if through == cost.value(last - 1, column_of[subset]):
                    previous = before
                    break
        g.mark_edge(previous, last, "path")
        subset = rest
        last = previous

    order = t.list("tour", of="cities")
    for city in tour:
        order.append(city)
    return best_length, tour


def run(input: dict, t: Tracer) -> None:
    held_karp(t.graph("cities", input["graph"]), t)
