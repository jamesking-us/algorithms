"""The shoelace formula: the signed area of a polygon from the cross products of its corners."""

from algoviz import TracedGrid, TracedPlane, Tracer


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def shoelace(plane: TracedPlane, t: Tracer, table: TracedGrid, xs: list[int], ys: list[int]) -> int:
    """Return twice the signed area of the polygon with corners (xs[i], ys[i]), listed in order.

    Positive when the corners run counter-clockwise, negative when they run clockwise. Each edge
    adds x * next y - next x * y: twice the signed area of the triangle from the origin to that edge.
    """
    n = len(xs)
    total = 0
    for i in range(n):
        j = (i + 1) % n
        plane.pair(i, j)
        down = xs[i] * ys[j]  # one lace of the shoe: x times the next y
        up = xs[j] * ys[i]  # the other lace: the next x times y
        term = down - up
        total += term
        # The triangle from the origin to this edge counts with a plus when the edge goes
        # counter-clockwise around the origin, and with a minus when it goes clockwise.
        triangle = [(0, 0), (xs[i], ys[i]), (xs[j], ys[j])]
        plane.path("triangle", triangle, closed=True, state="done" if term >= 0 else "rejected")
        table.set(i, 2, down)
        table.set(i, 3, up)
        table.set(i, 4, term)
        table.set(i, 5, total)
        t.set("twice the area", total)
    plane.path("triangle", [])
    return total


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Adds area")
    t.legend("rejected", "Takes area away")
    plane = t.plane("plane", input["plane"])
    xs = [x for x, _ in input["polygon"]]
    ys = [y for _, y in input["polygon"]]
    names = [name(i) for i in range(len(xs))]
    for i in range(len(xs)):
        plane.add(xs[i], ys[i], names[i])
    plane.add(0, 0, "O", "diamond")
    plane.path("polygon", [(xs[i], ys[i]) for i in range(len(xs))], closed=True)
    table = t.table("terms", names, ["x", "y", "x × next y", "next x × y", "term", "sum"])
    for i in range(len(xs)):
        table.set(i, 0, xs[i])
        table.set(i, 1, ys[i])
    total = shoelace(plane, t, table, xs, ys)
    # Half the sum is the area, and its sign says which way round the corners go.
    t.set("area", abs(total) / 2)
    t.set("orientation", "counter-clockwise" if total > 0 else "clockwise" if total < 0 else "none: no area")
