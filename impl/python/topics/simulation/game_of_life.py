"""Conway's Game of Life: every cell lives or dies by counting its eight neighbours, all at once.

A live cell with two or three live neighbours survives; a dead cell with exactly three comes
alive; every other cell is dead in the next generation. Each generation is computed from a copy
of the one before, so no cell sees a neighbour that has already changed.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

OFFSETS = ((-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1))


def live_neighbours(alive: list[list[bool]], r: int, c: int, wrap: bool) -> int:
    """How many of the eight cells around (r, c) are alive. With `wrap` the board is a torus."""
    rows, cols = len(alive), len(alive[0])
    count = 0
    for dr, dc in OFFSETS:
        nr, nc = r + dr, c + dc
        if wrap:
            nr, nc = (nr + rows) % rows, (nc + cols) % cols
        elif not (0 <= nr < rows and 0 <= nc < cols):
            continue  # off the edge of a bounded board: always dead
        if alive[nr][nc]:
            count += 1
    return count


def step(board: TracedGrid, alive: list[list[bool]], wrap: bool) -> list[list[bool]]:
    """One generation. Returns the new board; `alive` is the old one and is only read."""
    rows, cols = len(alive), len(alive[0])
    after = [[False] * cols for _ in range(rows)]
    for r in range(rows):
        for c in range(cols):
            n = live_neighbours(alive, r, c, wrap)
            after[r][c] = n == 3 or (alive[r][c] and n == 2)
            if after[r][c] and not alive[r][c]:
                board.mark(r, c, "frontier")  # will be born
            elif alive[r][c] and not after[r][c]:
                board.mark(r, c, "rejected")  # will die
    # Only now, with every decision taken, does the board change.
    for r in range(rows):
        for c in range(cols):
            if after[r][c] and not alive[r][c]:
                board.mark(r, c, "done")
            elif alive[r][c] and not after[r][c]:
                board.mark(r, c, "idle")
    return after


def population(alive: list[list[bool]]) -> int:
    return sum(row.count(True) for row in alive)


def game_of_life(board: TracedGrid, chart: TracedPlot, t: Tracer, alive: list[list[bool]], wrap: bool,
                 generations: int) -> tuple[list[list[bool]], int]:
    """Run until `generations` have passed or the board stops changing. Returns the board and the generation."""
    for r in range(board.rows()):
        for c in range(board.cols()):
            if alive[r][c]:
                board.mark(r, c, "done")
    generation = 0
    t.set("generation", generation)
    t.set("population", population(alive))
    chart.add("population", generation, population(alive))
    while generation < generations:
        after = step(board, alive, wrap)
        generation += 1
        t.set("generation", generation)
        t.set("population", population(after))
        chart.add("population", generation, population(after))
        if after == alive:
            t.note("Nothing changed: the board has settled into a still life.")
            return after, generation
        alive = after
    return alive, generation


def starting_board(input: dict, rows: int, cols: int) -> list[list[bool]]:
    """The cells drawn as O in the input, or, given a seed, a random soup in which each cell is alive with the given chance."""
    if "seed" in input:
        prng = Prng(input["seed"])
        return [[prng.next_int(100) < input["percent"] for _ in range(cols)] for _ in range(rows)]
    return [[ch == "O" for ch in line] for line in input["board"]["cells"]]


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Alive")
    t.legend("frontier", "Being born")
    t.legend("rejected", "Dying")
    board = t.grid("board", input["board"])
    chart = t.plot("population", ["population"], "generation", "cells alive")
    alive = starting_board(input, board.rows(), board.cols())
    game_of_life(board, chart, t, alive, input["wrap"], input["generations"])
