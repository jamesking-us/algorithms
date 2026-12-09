"""Minimum path sum: the cheapest way across a grid of costs, moving only right or down."""

from algoviz import TracedGrid, Tracer


def minimum_path_sum(cost: TracedGrid, t: Tracer) -> list[int]:
    """Return the cells, as numbers, of a cheapest path from the top left corner to the bottom right one."""
    rows, cols = cost.rows(), cost.cols()
    total = t.table("total", [str(r) for r in range(rows)], [str(c) for c in range(cols)])
    # total[r][c]: the cost of the cheapest path from the top left corner to (r, c), both ends included

    for r in range(rows):
        for c in range(cols):
            here = cost.get(r, c)
            if r == 0 and c == 0:
                total.set(r, c, here)
            elif r == 0:
                left = total.get(r, c - 1)
                total.set(r, c, left + here)  # the top row is reached only from the left
            elif c == 0:
                above = total.get(r - 1, c)
                total.set(r, c, above + here)  # the left column is reached only from above
            else:
                above = total.get(r - 1, c)
                left = total.get(r, c - 1)
                total.set(r, c, min(above, left) + here)
    t.set("cheapest", total.value(rows - 1, cols - 1))

    # Walk back from the bottom right corner, each time to the cheaper of the cells above and to the left.
    path = []
    r, c = rows - 1, cols - 1
    while True:
        total.mark(r, c, "path")
        cost.mark(r, c, "path")
        path.append(cost.cell(r, c))
        if r == 0 and c == 0:
            break
        if r == 0:
            c -= 1
        elif c == 0:
            r -= 1
        elif total.value(r - 1, c) <= total.value(r, c - 1):
            r -= 1
        else:
            c -= 1
    path.reverse()
    return path


def run(input: dict, t: Tracer) -> None:
    minimum_path_sum(t.grid("cost", input["cost"]), t)
