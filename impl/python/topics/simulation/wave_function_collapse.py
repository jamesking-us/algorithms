"""Wave function collapse: fill a grid with tiles so that every pair of neighbours is allowed by the rules.

Every cell starts with every tile possible; the grid shows how many are left. Repeatedly collapse the
undecided cell with the fewest possibilities (ties broken at random) to one tile, chosen at random
in proportion to the tile weights, then propagate: a neighbour keeps only the tiles that some
remaining tile of the changed cell allows next to it, and every cell that loses a tile passes the
change on. If a cell is left with no tile at all, that is a contradiction: start again.
"""

from algoviz import Prng, TracedGrid, Tracer

TILE_STATES = ("tree", "frontier", "done", "rejected", "pivot", "visited")  # the colour of each tile, in order
STEPS = ((-1, 0), (0, 1), (1, 0), (0, -1))


def count(options: int) -> int:
    """The number of tiles in a set of options (one bit per tile)."""
    k = 0
    while options:
        k += options & 1
        options >>= 1
    return k


def choose(options: int, weights: list[int], prng: Prng) -> int:
    """One of the options, at random in proportion to its weight."""
    total = sum(w for tile, w in enumerate(weights) if options >> tile & 1)
    x = prng.next_int(total)
    for tile, w in enumerate(weights):
        if options >> tile & 1:
            if x < w:
                return tile
            x -= w
    raise AssertionError("unreachable")


def lowest(possible: list[list[int]], prng: Prng) -> tuple[int, int] | None:
    """An undecided cell with the fewest options, at random among the ties; None when every cell is decided."""
    best, ties = 0, []
    for r, row in enumerate(possible):
        for c, options in enumerate(row):
            k = count(options)
            if k > 1 and (not ties or k < best):
                best, ties = k, [(r, c)]
            elif k > 1 and k == best:
                ties.append((r, c))
    return ties[prng.next_int(len(ties))] if ties else None


def show(world: TracedGrid, r: int, c: int, options: int) -> None:
    """Write the number of options; a decided cell takes its tile's colour, an empty one the contradiction's."""
    k = count(options)
    world.set(r, c, k)
    if k == 1:
        world.mark(r, c, TILE_STATES[options.bit_length() - 1])
    elif k == 0:
        world.mark(r, c, "path")


def propagate(world: TracedGrid, possible: list[list[int]], allowed: list[int], r: int, c: int) -> bool:
    """Spread the change at (r, c) to its neighbours, and theirs. False on a contradiction."""
    stack = [(r, c)]
    while stack:
        r, c = stack.pop()
        support = 0  # every tile that some remaining tile of (r, c) allows next to it
        for tile in range(len(allowed)):
            if possible[r][c] >> tile & 1:
                support |= allowed[tile]
        for dr, dc in STEPS:
            rr, cc = r + dr, c + dc
            if 0 <= rr < world.rows() and 0 <= cc < world.cols():
                narrowed = possible[rr][cc] & support
                if narrowed != possible[rr][cc]:
                    possible[rr][cc] = narrowed
                    show(world, rr, cc, narrowed)
                    if narrowed == 0:
                        return False
                    stack.append((rr, cc))
    return True


def wave_function_collapse(world: TracedGrid, t: Tracer, allowed: list[int], weights: list[int],
                           prng: Prng) -> list[list[int]]:
    """Fill the grid; start over after a contradiction. Returns the tile of every cell."""
    full = (1 << len(weights)) - 1
    possible = [[full] * world.cols() for _ in range(world.rows())]
    attempt = 1
    t.set("attempt", attempt)
    while True:
        cell = lowest(possible, prng)
        if cell is None:
            return [[options.bit_length() - 1 for options in row] for row in possible]
        r, c = cell
        world.mark(r, c, "active")
        possible[r][c] = 1 << choose(possible[r][c], weights, prng)
        show(world, r, c, possible[r][c])
        if not propagate(world, possible, allowed, r, c):
            t.note("Contradiction: a cell has no tile left. Wave function collapse does not backtrack: clear the grid and start again.")
            for r, row in enumerate(possible):
                for c, options in enumerate(row):
                    if options != full:
                        world.set(r, c, len(weights))
                        world.mark(r, c, "idle")
                        row[c] = full
            attempt += 1
            t.set("attempt", attempt)


def run(input: dict, t: Tracer) -> None:
    tiles = input["tiles"]
    index = {name: k for k, name in enumerate(tiles)}
    allowed = [0] * len(tiles)  # allowed[a]: the tiles that may sit next to tile a, one bit each
    for a, b in input["neighbours"]:
        allowed[index[a]] |= 1 << index[b]
        allowed[index[b]] |= 1 << index[a]
    t.legend("active", "Collapsing")
    for k, name in enumerate(tiles):
        t.legend(TILE_STATES[k], name.capitalize())
    t.legend("path", "Contradiction: no tile fits")
    t.grid("rules", {"values": [[allowed[a] >> b & 1 for b in range(len(tiles))] for a in range(len(tiles))],
                     "row_labels": tiles, "col_labels": tiles})  # 1: the two tiles may be neighbours
    world = t.grid("world", {"values": [[len(tiles)] * input["cols"] for _ in range(input["rows"])]})
    wave_function_collapse(world, t, allowed, input["weights"], Prng(input["seed"]))
