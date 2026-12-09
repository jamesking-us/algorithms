"""The SIR epidemic model, twice: people on a grid who meet four others a day, and the differential equations.

Everyone is susceptible (S), infected (I) or recovered (R). On the grid, each day every infected person meets four
people, either the neighbours above, right, below and left or four people picked at random from the whole grid,
infects each one who is susceptible with probability beta, and then recovers with probability gamma; all changes
are worked out from the day before. The basic reproduction number R0 is the number of people one case infects in
a population with no immunity: here R0 = 4 * beta / gamma, so beta = R0 * gamma / 4. The equations describe a
well-mixed population with the same R0, as fractions of it:
S' = -b * S * I, I' = b * S * I - gamma * I, R' = gamma * I, with b = R0 * gamma. They are integrated with RK4.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

SUSCEPTIBLE, INFECTED, RECOVERED = 0, 1, 2
STEPS = ((-1, 0), (0, 1), (1, 0), (0, -1))  # above, right, below, left
SUBSTEPS = 4  # RK4 steps per day


def contacts(n: int, r: int, c: int, mixing: str, prng: Prng) -> list[tuple[int, int]]:
    """The people (r, c) meets today: its neighbours on the grid, or four people anywhere."""
    if mixing == "neighbours":
        return [(r + dr, c + dc) for dr, dc in STEPS if 0 <= r + dr < n and 0 <= c + dc < n]
    met = []
    for _ in range(4):
        cell = prng.next_int(n * n)
        met.append((cell // n, cell % n))
    return met


def spread(grid: TracedGrid, people: list[list[int]], mixing: str, beta: float, gamma: float,
           prng: Prng) -> list[list[int]]:
    """One day on the grid. `people` is the day before and is only read; returns the new day. Infected people act
    in reading order: each meets its contacts and infects them, then may recover."""
    n = len(people)
    after = [row[:] for row in people]
    for r in range(n):
        for c in range(n):
            if people[r][c] != INFECTED:
                continue
            for mr, mc in contacts(n, r, c, mixing, prng):
                if after[mr][mc] == SUSCEPTIBLE and prng.next_double() < beta:
                    after[mr][mc] = INFECTED
                    grid.mark(mr, mc, "path")
            if prng.next_double() < gamma:
                after[r][c] = RECOVERED
                grid.mark(r, c, "done")
    return after


def derivative(s: float, i: float, b: float, gamma: float) -> tuple[float, float, float]:
    """(S', I', R') for the well-mixed model."""
    infections = b * s * i
    recoveries = gamma * i
    return -infections, infections - recoveries, recoveries


def rk4(s: float, i: float, r: float, b: float, gamma: float, h: float) -> tuple[float, float, float]:
    """One RK4 step of size h."""
    ds1, di1, dr1 = derivative(s, i, b, gamma)
    ds2, di2, dr2 = derivative(s + h / 2.0 * ds1, i + h / 2.0 * di1, b, gamma)
    ds3, di3, dr3 = derivative(s + h / 2.0 * ds2, i + h / 2.0 * di2, b, gamma)
    ds4, di4, dr4 = derivative(s + h * ds3, i + h * di3, b, gamma)
    return (s + h / 6.0 * (ds1 + 2.0 * ds2 + 2.0 * ds3 + ds4),
            i + h / 6.0 * (di1 + 2.0 * di2 + 2.0 * di3 + di4),
            r + h / 6.0 * (dr1 + 2.0 * dr2 + 2.0 * dr3 + dr4))


def count(people: list[list[int]], state: int) -> int:
    return sum(row.count(state) for row in people)


def plot_day(chart: TracedPlot, day: int, people: list[list[int]], s: float, i: float, r: float) -> None:
    """Add one day to the chart: the grid's fractions, then the equations'."""
    total = len(people) * len(people)
    chart.add("S grid", day, count(people, SUSCEPTIBLE) / total)
    chart.add("I grid", day, count(people, INFECTED) / total)
    chart.add("R grid", day, count(people, RECOVERED) / total)
    chart.add("S model", day, s)
    chart.add("I model", day, i)
    chart.add("R model", day, r)


def epidemic(grid: TracedGrid, chart: TracedPlot, t: Tracer, people: list[list[int]], mixing: str, r0: float,
             gamma: float, days: int, prng: Prng) -> list[list[int]]:
    """Run both models for `days` days, from the same starting fractions. The grid stops when nobody is infected."""
    beta = r0 * gamma / 4.0
    b = r0 * gamma
    total = len(people) * len(people)
    s = count(people, SUSCEPTIBLE) / total
    i = count(people, INFECTED) / total
    r = count(people, RECOVERED) / total
    plot_day(chart, 0, people, s, i, r)
    for day in range(1, days + 1):
        people = spread(grid, people, mixing, beta, gamma, prng)
        for _ in range(SUBSTEPS):
            s, i, r = rk4(s, i, r, b, gamma, 1.0 / SUBSTEPS)
        t.set("day", day)
        plot_day(chart, day, people, s, i, r)
        if count(people, INFECTED) == 0:
            t.note(f"Nobody on the grid is infected any more: {count(people, SUSCEPTIBLE)} of {total} never caught it.")
            break
    return people


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Infected")
    t.legend("done", "Recovered")
    t.legend("visited", "Vaccinated")
    n = input["size"]
    prng = Prng(input["seed"])
    grid = t.grid("people", {"cells": ["." * n] * n})
    people = [[SUSCEPTIBLE] * n for _ in range(n)]
    for r in range(n):
        for c in range(n):
            if prng.next_int(100) < input["vaccinated"]:
                people[r][c] = RECOVERED
                grid.mark(r, c, "visited")
    for r, c in input["infected"]:
        people[r][c] = INFECTED
        grid.mark(r, c, "path")
    chart = t.plot("epidemic", ["S grid", "I grid", "R grid", "S model", "I model", "R model"], "day",
                   "fraction of people")
    t.set("R0", input["r0"])
    t.set("beta", input["r0"] * input["gamma"] / 4.0)
    t.set("gamma", input["gamma"])
    epidemic(grid, chart, t, people, input["mixing"], input["r0"], input["gamma"], input["days"], prng)
