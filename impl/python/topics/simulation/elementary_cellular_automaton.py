"""Elementary cellular automata: a row of cells, each next state looked up from its three-cell neighbourhood.

A neighbourhood of three cells, each 0 or 1, is one of eight patterns, 111 down to 000. The rule
number, written in binary, lists the new state for each pattern: bit k is the new state for the
pattern whose value is k. Every generation is one row, and the rows fill the grid downwards.
"""

from algoviz import Prng, TracedGrid, Tracer

PATTERNS = ["111", "110", "101", "100", "011", "010", "001", "000"]


def rule_table(t: Tracer, rule: int) -> TracedGrid:
    """The rule written out as a table: under each pattern, the state it produces."""
    table = t.table("rule", [f"rule {rule}"], PATTERNS)
    for k in range(8):
        table.set(0, k, (rule >> (7 - k)) & 1)
    return table


def show_live(world: TracedGrid, r: int, c: int) -> None:
    """A live cell holds 1 and is coloured; a dead cell is left empty."""
    world.set(r, c, 1)
    world.mark(r, c, "done")


def cell_above(world: TracedGrid, row: list[int], r: int, c: int, wrap: bool) -> int:
    """The state of cell c of the previous row, which is row r - 1 of the grid. Off the ends: 0, or wrap around."""
    cols = len(row)
    if wrap:
        c = (c + cols) % cols
    elif c < 0 or c >= cols:
        return 0
    world.get(r - 1, c)
    return row[c]


def next_row(world: TracedGrid, table: TracedGrid, row: list[int], r: int, wrap: bool) -> list[int]:
    """Compute row r of the grid from row r - 1, which is `row`."""
    new = [0] * len(row)
    for c in range(len(row)):
        left = cell_above(world, row, r, c - 1, wrap)
        centre = cell_above(world, row, r, c, wrap)
        right = cell_above(world, row, r, c + 1, wrap)
        pattern = 4 * left + 2 * centre + right
        new[c] = table.get(0, 7 - pattern)
        if new[c] == 1:
            show_live(world, r, c)
    return new


def automaton(world: TracedGrid, table: TracedGrid, t: Tracer, first: list[int], wrap: bool, detailed_rows: int) -> list[list[int]]:
    """Fill the grid row by row. Rows after the first `detailed_rows` are computed without showing each lookup."""
    rows = [first]
    for c in range(len(first)):
        if first[c] == 1:
            show_live(world, 0, c)
    for r in range(1, world.rows()):
        detailed = r <= detailed_rows
        if r == detailed_rows + 1:
            t.note("Skipping ahead: each further row is worked out the same way, and only its result is shown.")
        if not detailed:
            t.pause()
        rows.append(next_row(world, table, rows[-1], r, wrap))
        if not detailed:
            t.resume()
            for c in range(len(first)):
                if rows[r][c] == 1:
                    show_live(world, r, c)
        t.set("generation", r)
    return rows


def first_row(input: dict, cols: int) -> list[int]:
    """The live cells drawn as O in the input's first row or, given a seed, each cell live with the given chance."""
    if "seed" in input:
        prng = Prng(input["seed"])
        return [1 if prng.next_int(100) < input["percent"] else 0 for _ in range(cols)]
    return [1 if ch == "O" else 0 for ch in input["world"]["cells"][0]]


def run(input: dict, t: Tracer) -> None:
    world = t.grid("world", input["world"])
    table = rule_table(t, input["rule"])
    automaton(world, table, t, first_row(input, world.cols()), input["wrap"], input["detailed_rows"])
