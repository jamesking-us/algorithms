"""Word search: find a word in a grid of letters along a path of neighbouring cells, using no cell twice.

Depth-first search with backtracking: mark a cell while it is on the path, unmark it on the way back.
"""

from algoviz import TracedText, Tracer

# Up, right, down, left: the order every grid in this project uses.
STEPS = [(-1, 0), (0, 1), (1, 0), (0, -1)]


class WordSearch:
    def __init__(self, rows: list[TracedText], word: TracedText, t: Tracer) -> None:
        self.rows = rows  # rows[r] is row r of the grid, one letter per cell
        self.word = word
        self.t = t
        self.on_path = [[False] * rows[0].size() for _ in rows]
        self.path: list[tuple[int, int]] = []

    def find(self) -> list[tuple[int, int]]:
        """Try every cell as the start. Return the cells of the first path that spells the word, or []."""
        for r in range(len(self.rows)):
            for c in range(self.rows[r].size()):
                if self.search(r, c, 0):
                    return self.path
        return []

    def search(self, r: int, c: int, i: int) -> bool:
        """Can the path go on from cell (r, c) and spell word[i:]?"""
        if not self.rows[r].equal(c, self.word, i):
            return False
        self.t.enter("search", row=r, col=c, i=i)
        self.on_path[r][c] = True  # mark: this cell is in use
        self.path.append((r, c))
        self.rows[r].mark(c, "path")
        self.word.mark(i, "path")
        if i + 1 == self.word.size():
            self.t.exit()
            return True
        for dr, dc in STEPS:
            nr, nc = r + dr, c + dc
            if 0 <= nr < len(self.rows) and 0 <= nc < self.rows[nr].size() and not self.on_path[nr][nc]:
                if self.search(nr, nc, i + 1):
                    self.t.exit()
                    return True
        self.on_path[r][c] = False  # unmark: a different path may use this cell
        self.path.pop()
        self.rows[r].mark(c, "idle")
        self.word.mark(i, "idle")
        self.t.exit()
        return False


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "On the path")
    grid = input["grid"]
    rows = [t.text(f"row {r}", grid[r]) for r in range(len(grid))]
    for r in range(1, len(rows)):
        rows[r].align(rows[0], 0)  # draw the rows one under another, as a grid
    word = t.text("word", input["word"])
    path = WordSearch(rows, word, t).find()
    if not path:
        t.note(f"No path of neighbouring cells spells {input['word']}")
