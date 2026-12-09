"""Simplex method: walk from corner to corner of the feasible region, each step improving the objective, until no neighbour is better."""

import math

from algoviz import TracedGrid, TracedPlane, Tracer

EPSILON = 1e-9  # entries closer to zero than this count as zero
NAMES = ["x", "y"]


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def describe(a: float, b: float, rhs: float) -> str:
    """A constraint as text, such as "x + 2y <= 8"."""
    text = ""
    for coefficient, name in ((a, "x"), (b, "y")):
        if coefficient == 0.0:
            continue
        if text:
            text += " - " if coefficient < 0.0 else " + "
        elif coefficient < 0.0:
            text += "-"
        if abs(coefficient) != 1.0:
            text += decimal(abs(coefficient))
        text += name
    return text + " <= " + decimal(rhs)


def line(plane: TracedPlane, a: float, b: float, rhs: float) -> list[tuple[float, float]]:
    """Two points on the line a·x + b·y = rhs, on opposite edges of the plane."""
    if abs(b) >= abs(a):
        return [(plane.x_min(), (rhs - a * plane.x_min()) / b), (plane.x_max(), (rhs - a * plane.x_max()) / b)]
    return [((rhs - b * plane.y_min()) / a, plane.y_min()), ((rhs - b * plane.y_max()) / a, plane.y_max())]


def clip(polygon: list[tuple[float, float]], a: float, b: float, rhs: float) -> list[tuple[float, float]]:
    """The part of a convex polygon where a·x + b·y <= rhs (one step of Sutherland-Hodgman clipping)."""
    kept = []
    for k in range(len(polygon)):
        px, py = polygon[k]
        qx, qy = polygon[(k + 1) % len(polygon)]
        p_over = a * px + b * py - rhs  # how far each end is past the line; <= 0 is inside
        q_over = a * qx + b * qy - rhs
        if p_over <= 0.0:
            kept.append((px, py))
        if (p_over <= 0.0) != (q_over <= 0.0):
            # Where the edge from p to q crosses the line. One end is inside and one is not,
            # so p_over - q_over is never 0, even for an edge lying along the line.
            share = p_over / (p_over - q_over)
            kept.append((px + share * (qx - px), py + share * (qy - py)))
    return kept


class Simplex:
    """The tableau of a problem "maximise c·(x, y) subject to A·(x, y) <= b, x >= 0, y >= 0", with b >= 0.

    One row per constraint and a last row for the objective, z; one column each for x and y,
    one slack column per constraint, and the right-hand side. Starting with every slack basic
    puts the walk at the corner (0, 0).
    """

    def __init__(self, tableau: TracedGrid, t: Tracer, constraints: list[list[float]], objective: list[float]) -> None:
        self.tableau = tableau
        self.t = t
        self.m = len(constraints)
        self.rhs = self.m + 2  # the column of the right-hand side
        self.basis = [2 + r for r in range(self.m)]  # which variable each row solves for: slack r to begin with
        for r in range(self.m):
            for c in range(self.rhs + 1):
                value = 0.0
                if c < 2:
                    value = float(constraints[r][c])
                elif c == 2 + r:
                    value = 1.0
                elif c == self.rhs:
                    value = float(constraints[r][2])
                tableau.set_real(r, c, value)
        # The objective row holds z - c·(x, y) = 0: a negative entry is a variable worth increasing.
        for c in range(self.rhs + 1):
            tableau.set_real(self.m, c, 0.0 - objective[c] if c < 2 else 0.0)

    def variable(self, c: int) -> str:
        return NAMES[c] if c < 2 else "s" + str(c - 1)

    def corner(self) -> tuple[float, float]:
        """Where the walk is: each basic variable equals its row's right-hand side, the others are 0."""
        at = [0.0, 0.0]
        for r in range(self.m):
            if self.basis[r] < 2:
                at[self.basis[r]] = self.tableau.real_value(r, self.rhs)
        return at[0], at[1]

    def entering(self) -> int:
        """The column with the most negative entry in the objective row (Dantzig's rule), or -1 if none is negative."""
        best = -1
        lowest = -EPSILON
        for c in range(self.rhs):
            value = self.tableau.get_real(self.m, c)
            if value < lowest:
                best = c
                lowest = value
        return best

    def leaving(self, column: int) -> int:
        """The ratio test: the row that limits how far the entering variable can grow, or -1 if nothing does.

        Only rows with a positive entry in the column limit it; the limit is rhs / entry. Of
        equal limits the upper row wins.
        """
        best = -1
        smallest = 0.0
        for r in range(self.m):
            entry = self.tableau.get_real(r, column)
            if entry > EPSILON:
                ratio = self.tableau.get_real(r, self.rhs) / entry
                self.t.set("ratio", ratio)
                if best < 0 or ratio < smallest:
                    best = r
                    smallest = ratio
        return best

    def pivot(self, row: int, column: int) -> None:
        """Make `column` basic in `row`: scale the row so the pivot is 1, then clear the column from every other row."""
        self.tableau.mark(row, column, "pivot")
        p = self.tableau.real_value(row, column)
        for c in range(self.rhs + 1):
            self.tableau.set_real(row, c, self.tableau.real_value(row, c) / p)
        for r in range(self.m + 1):
            factor = self.tableau.real_value(r, column)
            if r == row or factor == 0.0:
                continue
            for c in range(self.rhs + 1):
                self.tableau.set_real(r, c, self.tableau.real_value(r, c) - factor * self.tableau.real_value(row, c))
        self.tableau.mark(row, column, "idle")
        self.basis[row] = column
        self.t.set("basis", ", ".join(self.variable(c) for c in self.basis))


def run(input: dict, t: Tracer) -> None:
    constraints = input["constraints"]
    objective = input["objective"]
    m = len(constraints)
    plane = t.plane("feasible region", input["plane"])

    # The feasible region: the plane's rectangle cut down by x >= 0, y >= 0 and every constraint.
    region = [(plane.x_min(), plane.y_min()), (plane.x_max(), plane.y_min()), (plane.x_max(), plane.y_max()), (plane.x_min(), plane.y_max())]
    region = clip(region, -1.0, 0.0, 0.0)
    region = clip(region, 0.0, -1.0, 0.0)
    for a, b, rhs in constraints:
        region = clip(region, float(a), float(b), float(rhs))
        plane.path(describe(float(a), float(b), float(rhs)), line(plane, float(a), float(b), float(rhs)))
    plane.path("feasible region", region, closed=True, state="done")

    columns = NAMES + ["s" + str(r + 1) for r in range(m)] + ["rhs"]
    tableau = t.table("tableau", ["row " + str(r + 1) for r in range(m)] + ["z"], columns)
    simplex = Simplex(tableau, t, constraints, objective)
    t.set("basis", ", ".join(simplex.variable(c) for c in simplex.basis))
    corner = plane.add(0.0, 0.0, "corner", "diamond")
    plane.path("route", [(0.0, 0.0)], state="path")
    # Every point of this line has the same objective value as the corner: the walk pushes it outwards.
    plane.path("objective", line(plane, float(objective[0]), float(objective[1]), 0.0), state="frontier")
    t.set("z", 0.0)

    for pivots in range(input["max_pivots"] + 1):
        column = simplex.entering()
        if column < 0:
            t.note("No entry of the objective row is negative: no neighbouring corner is better, so this one is optimal")
            plane.mark(corner, "done")
            return
        if pivots == input["max_pivots"]:
            t.note(f"Stopped at the limit of {pivots} pivots")
            return
        t.set("entering", simplex.variable(column))
        row = simplex.leaving(column)
        t.set("ratio", None)
        if row < 0:
            # Nothing limits the entering variable: increase it for ever along this edge.
            x, y = simplex.corner()
            dx = 1.0 if column == 0 else 0.0
            dy = 1.0 if column == 1 else 0.0
            for r in range(m):
                if simplex.basis[r] < 2:
                    change = -tableau.real_value(r, column)
                    if simplex.basis[r] == 0:
                        dx = change
                    else:
                        dy = change
            reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min())
            plane.path("unbounded edge", [(x, y), (x + dx * reach, y + dy * reach)], state="rejected")
            plane.mark(corner, "rejected")
            t.note(f"No row limits {simplex.variable(column)}: the objective grows without bound along this edge")
            return
        t.set("leaving", simplex.variable(simplex.basis[row]))
        simplex.pivot(row, column)
        x, y = simplex.corner()
        plane.move(corner, x, y)
        plane.extend("route", x, y)
        z = tableau.real_value(m, simplex.rhs)
        plane.path("objective", line(plane, float(objective[0]), float(objective[1]), z), state="frontier")
        t.set("z", z)
