"""The Ising model: a lattice of spins, up or down, that prefer to agree with their neighbours, shaken by heat.

Each spin s is +1 or -1 and the energy is E = -(sum of s_i * s_j over neighbouring pairs), so agreeing
neighbours lower it. The lattice wraps round at the edges. The Metropolis algorithm samples the states a
magnet at temperature T visits: pick a random spin and work out the change dE that flipping it would make.
Flip it if dE <= 0; otherwise flip it only with probability exp(-dE / T). Cold lattices settle into large
domains that all point one way; hot ones stay a random mess. One sweep is as many attempts as there are spins.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer, fmath

STATE = {1: "frontier", -1: "visited"}  # spin up, spin down


def neighbour_sum(spins: list[list[int]], r: int, c: int) -> int:
    """The sum of the four neighbouring spins; the lattice wraps round at the edges."""
    n = len(spins)
    return spins[(r + n - 1) % n][c] + spins[r][(c + 1) % n] + spins[(r + 1) % n][c] + spins[r][(c + n - 1) % n]


def energy(spins: list[list[int]]) -> int:
    """-(sum of s_i * s_j over neighbouring pairs), each pair counted once: to the right and below."""
    n = len(spins)
    return -sum(spins[r][c] * (spins[r][(c + 1) % n] + spins[(r + 1) % n][c]) for r in range(n) for c in range(n))


def attempt(spins: list[list[int]], temperature: float, prng: Prng) -> tuple[int, int, int, bool]:
    """One Metropolis step. Returns the spin tried, the energy change of flipping it and whether it flipped."""
    n = len(spins)
    r = prng.next_int(n)
    c = prng.next_int(n)
    delta = 2 * spins[r][c] * neighbour_sum(spins, r, c)
    flip = delta <= 0 or prng.next_double() < fmath.exp(-delta / temperature)
    if flip:
        spins[r][c] = -spins[r][c]
    return r, c, delta, flip


def metropolis(lattice: TracedGrid, chart: TracedPlot, t: Tracer, spins: list[list[int]], temperature: float,
               sweeps: int, detailed: int, prng: Prng) -> None:
    """Run `sweeps` sweeps. The first `detailed` attempts are shown one by one; after that the lattice is
    redrawn once at the end of every sweep."""
    n = len(spins)
    e = energy(spins)
    m = sum(map(sum, spins))
    shown = [row[:] for row in spins]  # the lattice as last drawn
    t.set("energy", e)
    t.set("magnetisation", m)
    chart.add("energy", 0, e / (n * n))
    chart.add("magnetisation", 0, m / (n * n))
    for sweep in range(1, sweeps + 1):
        for k in range(n * n):
            step = (sweep - 1) * n * n + k
            if step == detailed:
                t.note(f"From here on the lattice is redrawn once per sweep of {n * n} attempts.")
            if step >= detailed:
                t.pause()
            r, c, delta, flip = attempt(spins, temperature, prng)
            lattice.mark(r, c, "active")
            if flip:
                e += delta
                m += 2 * spins[r][c]
                t.set("energy", e)
            lattice.mark(r, c, STATE[spins[r][c]])
            if step < detailed:
                shown[r][c] = spins[r][c]
        t.resume()
        for r in range(n):
            for c in range(n):
                if shown[r][c] != spins[r][c]:
                    shown[r][c] = spins[r][c]
                    lattice.mark(r, c, STATE[spins[r][c]])
        t.set("sweep", sweep)
        t.set("energy", e)
        t.set("magnetisation", m)
        chart.add("energy", sweep, e / (n * n))
        chart.add("magnetisation", sweep, m / (n * n))


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Spin up")
    t.legend("visited", "Spin down")
    t.legend("active", "Trying to flip")
    n = input["size"]
    prng = Prng(input["seed"])
    if input["start"] == "random":
        spins = [[1 - 2 * prng.next_int(2) for _ in range(n)] for _ in range(n)]
    else:
        spins = [[1] * n for _ in range(n)]
    lattice = t.grid("lattice", {"cells": ["." * n] * n})
    for r in range(n):
        for c in range(n):
            lattice.mark(r, c, STATE[spins[r][c]])
    chart = t.plot("measurements", ["energy", "magnetisation"], "sweep", "per spin")
    t.set("T", input["temperature"])
    metropolis(lattice, chart, t, spins, input["temperature"], input["sweeps"], input["detailed"], prng)
