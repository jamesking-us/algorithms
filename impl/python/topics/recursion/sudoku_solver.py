"""Sudoku solver: fill the empty cells one at a time, backtracking when a cell has no digit left."""

from algoviz import TracedGrid, Tracer


def solve_sudoku(grid: TracedGrid, t: Tracer) -> bool:
    """Fill every empty cell (value 0) of a 4x4 or 9x9 puzzle in place. Return False if it has no solution."""
    for cell in range(grid.size()):
        if grid.value(grid.row(cell), grid.col(cell)) != 0:
            grid.mark_cell(cell, "done")  # a given digit: it never changes
    solved = solve(grid, t, 0)
    if not solved:
        t.note("Every digit has been tried in the first empty cell: the puzzle has no solution")
    return solved


def solve(grid: TracedGrid, t: Tracer, start: int) -> bool:
    """Fill the empty cells numbered start and above, in reading order."""
    cell = next_empty(grid, start)
    if cell == grid.size():
        return True  # no empty cell is left
    r, c = grid.row(cell), grid.col(cell)
    t.enter("solve", r=r, c=c)
    grid.mark(r, c, "active")
    for digit in range(1, grid.rows() + 1):
        if allowed(grid, r, c, digit):
            grid.set(r, c, digit)
            if solve(grid, t, cell + 1):
                grid.mark(r, c, "done")
                t.exit()
                return True
            grid.set(r, c, 0)  # backtrack: the cells after this one cannot be filled
    grid.mark(r, c, "idle")
    t.exit()
    return False


def next_empty(grid: TracedGrid, start: int) -> int:
    """The first empty cell numbered start or above, or the number of cells if there is none."""
    cell = start
    while cell < grid.size() and grid.value(grid.row(cell), grid.col(cell)) != 0:
        cell += 1
    return cell


def allowed(grid: TracedGrid, r: int, c: int, digit: int) -> bool:
    """Is the digit absent from this cell's row, column and box?"""
    n = grid.rows()
    box = 2 if n == 4 else 3
    top, left = r - r % box, c - c % box
    for k in range(n):
        if grid.value(r, k) == digit or grid.value(k, c) == digit:
            return False
        if grid.value(top + k // box, left + k % box) == digit:
            return False
    return True


def run(input: dict, t: Tracer) -> None:
    solve_sudoku(t.grid("grid", input["grid"]), t)
