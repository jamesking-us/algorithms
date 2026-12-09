"""Knight's tour: visit every square once with a knight, always moving to the square with the fewest onward moves.

That rule, Warnsdorff's, almost never meets a dead end. When it does, the search backs up and tries
the next square in the same order.
"""

from algoviz import TracedGrid, Tracer

# The eight knight moves, clockwise from two up and one right. Ties between squares are broken in this order.
MOVES = [(-2, 1), (-1, 2), (1, 2), (2, 1), (2, -1), (1, -2), (-1, -2), (-2, -1)]


class KnightsTour:
    """Searches for a tour of an n-by-n board, numbering the squares in the order the knight visits them."""

    def __init__(self, board: TracedGrid, t: Tracer) -> None:
        self.board = board
        self.t = t
        self.n = board.rows()
        self.visited = [[False] * self.n for _ in range(self.n)]
        self.backtracks = 0

    def free(self, r: int, c: int) -> bool:
        """Is (r, c) on the board and not visited yet?"""
        return 0 <= r < self.n and 0 <= c < self.n and not self.visited[r][c]

    def onward(self, r: int, c: int) -> int:
        """How many free squares a knight standing on (r, c) could jump to."""
        count = 0
        for dr, dc in MOVES:
            if self.free(r + dr, c + dc):
                count += 1
        return count

    def visit(self, r: int, c: int, move: int) -> bool:
        """The knight makes its move-th jump to (r, c). Complete the tour from there, or return False."""
        board = self.board
        self.visited[r][c] = True
        board.set(r, c, move)
        if move == self.n * self.n:
            board.mark(r, c, "path")  # the last square: every square has its number
            return True
        board.mark(r, c, "active")

        # Warnsdorff's rule: look at every free square in reach and count its onward moves.
        candidates = []  # (onward moves, row, column), in the order of MOVES
        for dr, dc in MOVES:
            if self.free(r + dr, c + dc):
                degree = self.onward(r + dr, c + dc)
                board.set(r + dr, c + dc, degree)  # shown on the empty square until the choice is made
                candidates.append((degree, r + dr, c + dc))
        # Fewest onward moves first; the sort is stable, so ties keep the order of MOVES.
        candidates.sort(key=lambda candidate: candidate[0])
        for _, nr, nc in candidates:
            board.clear(nr, nc)
        if not candidates:
            board.mark(r, c, "rejected")  # a dead end before the board is full

        for _, nr, nc in candidates:
            board.mark(r, c, "visited")
            if self.visit(nr, nc, move + 1):
                return True
            self.backtracks += 1  # back here: try the next square in the same order
            self.t.set("backtracks", self.backtracks)
            board.mark(r, c, "active")

        # Every square in reach led to a dead end: take this jump back.
        self.visited[r][c] = False
        board.clear(r, c)
        board.mark(r, c, "idle")
        return False


def knights_tour(board: TracedGrid, t: Tracer, row: int, col: int) -> bool:
    """Look for a tour of the board starting at (row, col). The board's cells end up holding the move numbers."""
    tour = KnightsTour(board, t)
    found = tour.visit(row, col, 1)
    if found:
        board.mark(row, col, "path")
    else:
        t.note("Every order has been tried: there is no tour from this square")
    return found


def run(input: dict, t: Tracer) -> None:
    n = input["n"]
    rows = [str(n - r) for r in range(n)]
    cols = [chr(ord("a") + c) for c in range(n)]
    board = t.table("board", rows, cols)
    t.legend("active", "Knight")
    t.legend("visited", "Visited")
    t.legend("rejected", "Dead end")
    t.legend("path", "First and last square")
    knights_tour(board, t, input["start"][0], input["start"][1])
