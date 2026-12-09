"""Flood fill: paint every cell that can be reached from a start cell, by recursion."""

from algoviz import TracedGrid, Tracer


def flood_fill(grid: TracedGrid, t: Tracer, start: int) -> list[int]:
    """Return the cells reachable from start, in the order they were painted."""
    painted = [False] * grid.size()
    order: list[int] = []
    fill(grid, t, start, 1, painted, order)
    t.set("painted", len(order))
    return order


def fill(grid: TracedGrid, t: Tracer, cell: int, depth: int, painted: list[bool], order: list[int]) -> None:
    """Paint this cell, then every unpainted cell that can be reached through it."""
    t.enter("fill", r=grid.row(cell), c=grid.col(cell))
    painted[cell] = True
    order.append(cell)
    grid.set_cell(cell, depth)  # how many calls are open, this one included
    grid.mark_cell(cell, "active")
    for neighbor in grid.neighbors(cell):
        if not painted[neighbor]:
            fill(grid, t, neighbor, depth + 1, painted, order)
    grid.mark_cell(cell, "done")
    t.exit()


def run(input: dict, t: Tracer) -> None:
    grid = t.grid("grid", input["grid"])
    flood_fill(grid, t, grid.cell(*input["start"]))
