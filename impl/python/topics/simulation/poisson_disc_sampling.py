"""Poisson-disc sampling (Bridson's algorithm): random points, no two closer than r, packed until no more fit.

An active list holds the points that may still have room around them. Repeatedly pick one at
random and throw up to k candidates into the ring between r and 2r around it. A candidate is kept
if no point lies within r of it; then it becomes active too. If all k candidates fail, the point
is retired. A background grid of cells of side r / sqrt(2) holds at most one point per cell, so
checking a candidate means looking at the 5 by 5 cells around it, not at every point.
"""

from algoviz import Prng, TracedGrid, TracedPlane, Tracer, fmath

TAU = 6.283185307179586
SQRT2 = 1.4142135623730951


def ring(x: float, y: float, radius: float) -> list[tuple[float, float]]:
    """Twenty-four points round a circle."""
    return [(x + radius * fmath.cos(TAU * k / 24), y + radius * fmath.sin(TAU * k / 24)) for k in range(24)]


class Sampler:
    def __init__(self, plane: TracedPlane, background: TracedGrid, radius: float, cell: float) -> None:
        self.plane = plane
        self.background = background
        self.radius = radius
        self.cell = cell
        self.owner = [[-1] * background.cols() for _ in range(background.rows())]  # owner[j][i]: the point in a cell

    def cell_of(self, x: float, y: float) -> tuple[int, int]:
        """The background cell (column i, row j counted from the bottom) that holds the position."""
        return int((x - self.plane.x_min()) / self.cell), int((y - self.plane.y_min()) / self.cell)

    def conflict(self, x: float, y: float) -> int:
        """A point closer than r to (x, y), or -1. Only the 5 by 5 cells around its cell can hold one."""
        i, j = self.cell_of(x, y)
        for jj in range(max(j - 2, 0), min(j + 3, len(self.owner))):
            for ii in range(max(i - 2, 0), min(i + 3, len(self.owner[0]))):
                q = self.owner[jj][ii]
                if q >= 0:
                    dx = self.plane.x(q) - x
                    dy = self.plane.y(q) - y
                    if dx * dx + dy * dy < self.radius * self.radius:
                        return q
        return -1

    def keep(self, x: float, y: float) -> int:
        """Add a point, record it in its background cell and make it active."""
        p = self.plane.add(x, y)
        i, j = self.cell_of(x, y)
        self.owner[j][i] = p
        self.background.set(self.background.rows() - 1 - j, i, p)  # the grid's top row is the top of the plane
        self.plane.mark(p, "frontier")
        return p


def poisson_disc(plane: TracedPlane, background: TracedGrid, t: Tracer, radius: float, tries: int,
                 prng: Prng) -> list[int]:
    """Bridson's algorithm. Returns the points, in the order they were kept."""
    sampler = Sampler(plane, background, radius, radius / SQRT2)
    width = plane.x_max() - plane.x_min()
    height = plane.y_max() - plane.y_min()
    x = plane.x_min() + prng.next_double() * width
    y = plane.y_min() + prng.next_double() * height
    points = [sampler.keep(x, y)]
    active = [points[0]]
    t.set("active", len(active))
    while active:
        k = prng.next_int(len(active))
        p = active[k]
        plane.mark(p, "active")
        plane.path("inner", ring(plane.x(p), plane.y(p), radius), closed=True, state="active")
        plane.path("outer", ring(plane.x(p), plane.y(p), 2.0 * radius), closed=True, state="active")
        found = False
        thrown: list[int] = []  # candidates that failed, removed together at the end of the round
        for _ in range(tries):
            angle = TAU * prng.next_double()
            distance = radius * (1.0 + prng.next_double())
            x = plane.x(p) + distance * fmath.cos(angle)
            y = plane.y(p) + distance * fmath.sin(angle)
            if not (plane.x_min() <= x < plane.x_max() and plane.y_min() <= y < plane.y_max()):
                continue  # outside the plane: a wasted try
            q = sampler.conflict(x, y)
            if q < 0:
                points.append(sampler.keep(x, y))
                active.append(points[-1])
                found = True
                break
            candidate = plane.add(x, y)
            plane.pair(candidate, q)  # too close to q
            thrown.append(candidate)
        if thrown:
            plane.remove_all(thrown)
        if found:
            plane.mark(p, "frontier")
        else:
            active[k] = active[-1]  # no room around p: retire it
            active.pop()
            plane.mark(p, "done")
        t.set("active", len(active))
        t.set("points", len(points))
    plane.path("inner", [])
    plane.path("outer", [])
    return points


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Active")
    t.legend("active", "Throwing around this point")
    t.legend("done", "Retired: no room left")
    plane = t.plane("plane", input["plane"])
    radius = input["radius"]
    cell = radius / SQRT2
    cols = int((plane.x_max() - plane.x_min()) / cell) + 1
    rows = int((plane.y_max() - plane.y_min()) / cell) + 1
    background = t.grid("background", {"cells": ["." * cols] * rows})
    t.set("r", radius)
    t.set("k", input["tries"])
    poisson_disc(plane, background, t, radius, input["tries"], Prng(input["seed"]))
