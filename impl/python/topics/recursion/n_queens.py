"""N-Queens: place n queens on an n-by-n board so that no two attack each other, by backtracking."""

from algoviz import TracedGrid, Tracer


def n_queens(n: int, t: Tracer) -> list[int]:
    """Return the column of the queen in each row for the first solution found, or [] if there is none."""
    rows = [str(r + 1) for r in range(n)]
    cols = [chr(ord("a") + c) for c in range(n)]
    board = t.table("board", rows, cols)
    queens: list[int] = []  # queens[r] is the column of the queen in row r
    if place(board, t, queens, 0):
        for row in range(n):
            board.mark(row, queens[row], "done")
    else:
        t.note("Every square of the first row has been tried: the queens do not fit")
    return queens


def place(board: TracedGrid, t: Tracer, queens: list[int], row: int) -> bool:
    """Put a queen in this row and in every row below it. Return False if that cannot be done."""
    t.enter("place", row=row)
    n = board.rows()
    if row == n:
        t.exit()
        return True  # every row has its queen
    for col in range(n):
        if attacked(queens, row, col):
            board.mark(row, col, "rejected")
            continue
        queens.append(col)
        board.set(row, col, 1)
        board.mark(row, col, "active")
        if place(board, t, queens, row + 1):
            t.exit()
            return True
        queens.pop()  # backtrack: the rows below cannot be completed with a queen here
        board.set(row, col, 0)
        board.mark(row, col, "rejected")
    for col in range(n):
        board.mark(row, col, "idle")  # the row is exhausted: wipe it before going back up
    t.exit()
    return False


def attacked(queens: list[int], row: int, col: int) -> bool:
    """Does a queen in an earlier row share this square's column or one of its diagonals?"""
    for r, c in enumerate(queens):
        if c == col or abs(c - col) == row - r:
            return True
    return False


def run(input: dict, t: Tracer) -> None:
    n_queens(input["n"], t)
