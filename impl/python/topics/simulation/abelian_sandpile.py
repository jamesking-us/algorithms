"""Abelian sandpile: drop grains one at a time; a cell holding four or more topples, one grain to each neighbour.

A toppling can push neighbours to four in turn, so one grain may set off an avalanche. Grains
pushed over the edge of the grid are lost, which is why every avalanche ends. The pile it settles
into does not depend on the order in which unstable cells topple: that is what "abelian" means.
"""

from algoviz import Prng, TracedGrid, TracedPlot, TracedQueue, Tracer

SHADES = ("idle", "tree", "done", "frontier")  # 0, 1, 2 and 3 grains; four or more is unstable
STEPS = ((-1, 0), (0, 1), (1, 0), (0, -1))


def shade(height: int) -> str:
    return SHADES[height] if height < 4 else "path"


def place(pile: TracedGrid, r: int, c: int, height: int) -> None:
    """Write a cell's new height, coloured by how many grains it holds."""
    pile.set(r, c, height)
    pile.mark(r, c, shade(height))


def add_grain(pile: TracedGrid, unstable: TracedQueue, r: int, c: int) -> tuple[int, int]:
    """Drop one grain on (r, c) and topple until no cell holds four. Returns the topplings and the grains lost."""
    height = pile.value(r, c) + 1
    place(pile, r, c, height)
    if height == 4:
        unstable.push(pile.cell(r, c))
    topplings = lost = 0
    while not unstable.empty():
        cell = unstable.pop()
        r, c = pile.row(cell), pile.col(cell)
        height = pile.value(r, c) - 4
        place(pile, r, c, height)
        topplings += 1
        for dr, dc in STEPS:
            nr, nc = r + dr, c + dc
            if not (0 <= nr < pile.rows() and 0 <= nc < pile.cols()):
                lost += 1  # over the edge: this grain leaves the pile
                continue
            grown = pile.value(nr, nc) + 1
            place(pile, nr, nc, grown)
            if grown == 4:
                unstable.push(pile.cell(nr, nc))
        if height >= 4:
            unstable.push(cell)  # it still holds four or more: it topples again later
    return topplings, lost


def heights(pile: TracedGrid) -> list[list[int]]:
    return [[pile.value(r, c) for c in range(pile.cols())] for r in range(pile.rows())]


def sandpile(pile: TracedGrid, unstable: TracedQueue, chart: TracedPlot, t: Tracer, grains: int, prng: Prng | None,
             detailed: int, show_every: int) -> int:
    """Drop `grains` grains, at the centre or, given a Prng, on random cells. Returns the grains lost.

    The first `detailed` grains are shown toppling by toppling. After that the pile is shown
    every `show_every` grains: only the cells that changed are redrawn.
    """
    for r in range(pile.rows()):
        for c in range(pile.cols()):
            if pile.value(r, c) > 0:
                pile.mark(r, c, shade(pile.value(r, c)))
    shown: list[list[int]] = []  # what the picture shows while recording is paused
    avalanches: list[tuple[int, int]] = []  # (grain, topplings), charted when the pile is next shown
    lost = 0
    for grain in range(1, grains + 1):
        if grain == detailed + 1:
            t.note(f"Skipping ahead: from here on the pile is shown every {show_every} grains.")
            shown = heights(pile)
            t.pause()
        r, c = pile.rows() // 2, pile.cols() // 2
        if prng is not None:
            r = prng.next_int(pile.rows())
            c = prng.next_int(pile.cols())
        topplings, fallen = add_grain(pile, unstable, r, c)
        lost += fallen
        if topplings > 0:
            avalanches.append((grain, topplings))
        if grain > detailed:
            if grain % show_every != 0 and grain != grains:
                continue
            t.resume()
            for rr in range(pile.rows()):
                for cc in range(pile.cols()):
                    if pile.value(rr, cc) != shown[rr][cc]:
                        place(pile, rr, cc, pile.value(rr, cc))
            shown = heights(pile)
        for when, size in avalanches:
            chart.add("topplings", when, size)
        avalanches = []
        t.set("grains dropped", grain)
        t.set("topplings", topplings)
        t.set("grains lost", lost)
        if grain > detailed:
            t.pause()
    t.resume()
    return lost


def run(input: dict, t: Tracer) -> None:
    t.legend("tree", "1 grain")
    t.legend("done", "2 grains")
    t.legend("frontier", "3 grains")
    t.legend("path", "Unstable: 4 or more")
    n = input["size"]
    prng = Prng(input["seed"]) if "seed" in input else None
    start = [[0] * n for _ in range(n)]
    if input.get("start") == "random":
        start = [[prng.next_int(4) for _ in range(n)] for _ in range(n)]
    pile = t.grid("pile", {"values": start})
    unstable = t.queue("unstable", of="pile")
    chart = t.plot("avalanches", ["topplings"], "grain", "topplings")
    sandpile(pile, unstable, chart, t, input["grains"], prng if input["drop"] == "random" else None,
             input["detailed"], input["show_every"])
