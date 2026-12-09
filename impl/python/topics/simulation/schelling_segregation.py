"""Schelling's segregation model: mild preferences of individuals add up to a sharply divided town.

Agents of two groups live on a grid with some empty cells. An agent is content if at least a given share of its
occupied neighbours (the up to eight cells around it) belong to its own group, and an agent with no neighbours is
content. In every round each agent that is not content moves to an empty cell chosen at random. Rounds go on until
everyone is content or the rounds run out. Even agents who would happily be in a minority end up in large
single-group neighbourhoods.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

EMPTY = 0
STATE = {1: "visited", 2: "active"}  # the mark of each group
AROUND = ((-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1))


def neighbours(town: list[list[int]], r: int, c: int) -> tuple[int, int]:
    """How many of the occupied cells around (r, c) hold the same group as (r, c), and how many are occupied."""
    n = len(town)
    same = occupied = 0
    for dr, dc in AROUND:
        nr, nc = r + dr, c + dc
        if 0 <= nr < n and 0 <= nc < n and town[nr][nc] != EMPTY:
            occupied += 1
            if town[nr][nc] == town[r][c]:
                same += 1
    return same, occupied


def content(town: list[list[int]], r: int, c: int, similar: int) -> bool:
    """At least `similar` percent of the agent's neighbours are like it (in whole numbers: no rounding)."""
    same, occupied = neighbours(town, r, c)
    return same * 100 >= similar * occupied


def similarity(town: list[list[int]]) -> float:
    """The percentage of all agents' neighbours that belong to the agent's own group."""
    n = len(town)
    same_total = occupied_total = 0
    for r in range(n):
        for c in range(n):
            if town[r][c] != EMPTY:
                same, occupied = neighbours(town, r, c)
                same_total += same
                occupied_total += occupied
    return 100.0 * same_total / occupied_total if occupied_total > 0 else 100.0


def one_round(grid: TracedGrid, town: list[list[int]], similar: int, prng: Prng) -> int:
    """Visit the agents in reading order, as they stood when the round began; move each one that is not content to
    a random empty cell. Returns the number of moves."""
    n = len(town)
    agents = [(r, c) for r in range(n) for c in range(n) if town[r][c] != EMPTY]
    moves = 0
    for r, c in agents:
        if content(town, r, c, similar):
            continue
        empties = [(er, ec) for er in range(n) for ec in range(n) if town[er][ec] == EMPTY]
        er, ec = empties[prng.next_int(len(empties))]
        group = town[r][c]
        grid.mark(r, c, "target")
        town[er][ec] = group
        town[r][c] = EMPTY
        grid.mark(r, c, "idle")
        grid.mark(er, ec, STATE[group])
        moves += 1
    return moves


def schelling(grid: TracedGrid, chart: TracedPlot, t: Tracer, town: list[list[int]], similar: int, rounds: int,
              prng: Prng) -> int:
    """Run rounds until nobody moves or `rounds` have passed. Returns the number of rounds that had moves."""
    agents = sum(1 for row in town for cell in row if cell != EMPTY)
    chart.add("similar neighbours", 0, similarity(town))
    for number in range(1, rounds + 1):
        t.set("round", number)
        moves = one_round(grid, town, similar, prng)
        chart.add("similar neighbours", number, similarity(town))
        chart.add("agents moving", number, 100.0 * moves / agents if agents > 0 else 0.0)
        if moves == 0:
            t.note("Every agent is content: nobody moves any more.")
            return number - 1
    return rounds


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Blue group")
    t.legend("active", "Orange group")
    t.legend("target", "Not content: moving")
    n = input["size"]
    prng = Prng(input["seed"])
    cells = [1] * input["blue"] + [2] * input["orange"] + [EMPTY] * (n * n - input["blue"] - input["orange"])
    prng.shuffle(cells)
    town = [cells[r * n:(r + 1) * n] for r in range(n)]
    grid = t.grid("town", {"cells": ["." * n] * n})
    for r in range(n):
        for c in range(n):
            if town[r][c] != EMPTY:
                grid.mark(r, c, STATE[town[r][c]])
    chart = t.plot("segregation", ["similar neighbours", "agents moving"], "round", "percent")
    t.set("wants alike (%)", input["similar"])
    schelling(grid, chart, t, town, input["similar"], input["rounds"], prng)
