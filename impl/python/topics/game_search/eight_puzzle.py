"""The eight puzzle by A*: slide tiles into order, always expanding the board that looks cheapest to finish from."""

from algoviz import TracedGrid, Tracer

GOAL = [1, 2, 3, 4, 5, 6, 7, 8, 0]  # 0 is the blank
ROW_STEP = [-1, 0, 1, 0]  # the blank moves up, right, down, left
COL_STEP = [0, 1, 0, -1]


def encode(tiles: list[int]) -> int:
    """A board as one number, its tiles read row by row: 123456780 is the goal."""
    code = 0
    for tile in tiles:
        code = code * 10 + tile
    return code


def decode(code: int) -> list[int]:
    tiles = [0] * 9
    for i in range(8, -1, -1):
        tiles[i] = code % 10
        code //= 10
    return tiles


def solvable(tiles: list[int]) -> bool:
    """A slide never changes whether the number of tile pairs out of order is even, and the goal has none."""
    inversions = 0
    for i in range(9):
        for j in range(i + 1, 9):
            if tiles[i] != 0 and tiles[j] != 0 and tiles[i] > tiles[j]:
                inversions += 1
    return inversions % 2 == 0


def manhattan(tiles: list[int]) -> int:
    """How far every tile is from its place, in moves, ignoring that tiles block each other."""
    total = 0
    for i in range(9):
        if tiles[i] != 0:
            home = tiles[i] - 1
            total += abs(i // 3 - home // 3) + abs(i % 3 - home % 3)
    return total


def misplaced(tiles: list[int]) -> int:
    """How many tiles are not in their place: each needs at least one move."""
    count = 0
    for i in range(9):
        if tiles[i] != 0 and tiles[i] != GOAL[i]:
            count += 1
    return count


class EightPuzzle:
    def __init__(self, board: TracedGrid, heuristic: str, t: Tracer) -> None:
        self.board = board
        self.heuristic = heuristic
        self.t = t
        self.shown = [0] * 9  # the tiles the board on screen holds
        for i in range(9):
            self.shown[i] = board.value(i // 3, i % 3)

    def estimate(self, tiles: list[int]) -> int:
        return manhattan(tiles) if self.heuristic == "manhattan" else misplaced(tiles)

    def show(self, tiles: list[int]) -> None:
        """Put a board on screen, changing only the cells that differ."""
        for i in range(9):
            if tiles[i] != self.shown[i]:
                if tiles[i] == 0:
                    self.board.clear(i // 3, i % 3)
                else:
                    self.board.set(i // 3, i % 3, tiles[i])
                self.shown[i] = tiles[i]

    def search(self, start: list[int]) -> list[int]:
        """A*: expand boards in order of moves made so far plus estimated moves still to make.

        Both heuristics never overestimate, so the first time the goal is expanded its path is
        as short as possible. Returns the boards from start to goal, as numbers.
        """
        t = self.t
        open_list = t.priority_queue("open")
        moves = {encode(start): 0}  # the fewest moves known to reach each board
        parent = {encode(start): -1}
        closed = set()
        open_list.push(encode(start), self.estimate(start))
        expanded = 0
        goal = encode(GOAL)
        while not open_list.empty():
            code = open_list.pop()
            if code in closed:
                continue  # an older entry for a board already expanded by a shorter way
            closed.add(code)
            tiles = decode(code)
            self.show(tiles)
            expanded += 1
            t.set("moves made", moves[code])
            t.set("estimate left", self.estimate(tiles))
            t.set("expanded", expanded)
            if code == goal:
                break
            blank = tiles.index(0)
            for k in range(4):
                r, c = blank // 3 + ROW_STEP[k], blank % 3 + COL_STEP[k]
                if r < 0 or r > 2 or c < 0 or c > 2:
                    continue
                child = list(tiles)
                child[blank], child[r * 3 + c] = child[r * 3 + c], 0
                child_code = encode(child)
                if child_code in closed:
                    continue
                if child_code not in moves or moves[code] + 1 < moves[child_code]:
                    moves[child_code] = moves[code] + 1
                    parent[child_code] = code
                    open_list.push(child_code, moves[child_code] + self.estimate(child))
        path = [goal]
        while parent[path[-1]] != -1:
            path.append(parent[path[-1]])
        path.reverse()
        t.note(f"Solved in {len(path) - 1} moves after expanding {expanded} boards. Now the moves from the start")
        return path

    def replay(self, path: list[int]) -> None:
        """Show the solution one slide at a time, marking each tile that moves."""
        self.show(decode(path[0]))
        self.t.set("estimate left", None)
        self.t.set("expanded", None)
        landed = -1
        for k in range(1, len(path)):
            if landed != -1:
                self.board.mark(landed // 3, landed % 3, "idle")
            landed = decode(path[k - 1]).index(0)  # the tile slides into where the blank was
            self.t.set("moves made", k)
            self.show(decode(path[k]))
            self.board.mark(landed // 3, landed % 3, "path")


def show_disorder(board: TracedGrid, tiles: list[int], t: Tracer) -> int:
    """Count, on screen, the pairs of tiles out of order when the board is read row by row,
    marking the tiles that are part of such a pair. Returns the count."""
    pairs = 0
    t.set("pairs out of order", pairs)
    involved = [False] * 9
    for i in range(9):
        if tiles[i] == 0:
            continue
        board.mark(i // 3, i % 3, "active")
        for j in range(i + 1, 9):
            if tiles[j] != 0 and tiles[i] > tiles[j]:
                pairs += 1
                t.set("pairs out of order", pairs)
                involved[i] = involved[j] = True
                board.mark(j // 3, j % 3, "rejected")
        board.mark(i // 3, i % 3, "rejected" if involved[i] else "visited")
    return pairs


def run(input: dict, t: Tracer) -> None:
    tiles = [tile for row in input["board"] for tile in row]
    board = t.grid("board", {"values": [[tile if tile != 0 else None for tile in row] for row in input["board"]]})
    if not solvable(tiles):
        pairs = show_disorder(board, tiles, t)
        counted = "1 pair of tiles is" if pairs == 1 else f"{pairs} pairs of tiles are"
        t.note(f"{counted} out of order, an odd number. Every slide keeps that number odd or even, and the goal has none: no solution")
        return
    puzzle = EightPuzzle(board, input["heuristic"], t)
    path = puzzle.search(tiles)
    puzzle.replay(path)
