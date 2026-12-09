"""Closest pair of points by divide and conquer: split with a line, solve each side, check a strip."""

import math

from algoviz import TracedPlane, Tracer


def square_root(value: float) -> float:
    """A square root by Newton's iteration, used only to draw the strip at its true width.

    The search itself never needs one. It is written out, with a fixed number of steps, so that
    all four languages of this site compute exactly the same number.
    """
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(40):
        root = (root + value / root) / 2.0
    return root


def merge_by_y(plane: TracedPlane, low: list[int], high: list[int]) -> list[int]:
    """Merge two lists of points that are each in order of y, as merge sort does."""
    merged = []
    i = 0
    j = 0
    while i < len(low) and j < len(high):
        if plane.y(high[j]) < plane.y(low[i]):
            merged.append(high[j])
            j += 1
        else:
            merged.append(low[i])
            i += 1
    return merged + low[i:] + high[j:]


class ClosestPair:
    """Finds the two points of a plane that are nearest to each other.

    The points are numbered from left to right, so points lo..hi are a vertical slab of the plane.
    Distances are kept squared: the smaller of two squares belongs to the smaller of two distances,
    so no square root is needed to compare them.
    """

    def __init__(self, plane: TracedPlane, t: Tracer) -> None:
        self.plane = plane
        self.t = t
        self.best = math.inf  # the smallest squared distance measured so far
        self.pair = (-1, -1)  # the two points that are that far apart

    def measure(self, a: int, b: int) -> None:
        """Measure one pair, and remember it if it is the closest so far."""
        plane = self.plane
        plane.pair(a, b)
        dx = plane.x(b) - plane.x(a)
        dy = plane.y(b) - plane.y(a)
        squared = dx * dx + dy * dy
        if squared < self.best:
            self.best = squared
            self.pair = (a, b)
            plane.path("closest pair", [(plane.x(a), plane.y(a)), (plane.x(b), plane.y(b))], state="path")
            self.t.set("best squared distance", squared)

    def draw_line(self, x: float) -> None:
        """Show the vertical line that divides the slab being solved."""
        self.plane.path("dividing line", [(x, self.plane.y_min()), (x, self.plane.y_max())], state="pivot")

    def draw_strip(self, west: float, east: float) -> None:
        """Show the strip around the dividing line as a box from the bottom of the plane to the top."""
        low = self.plane.y_min()
        high = self.plane.y_max()
        box = [(west, low), (east, low), (east, high), (west, high)]
        self.plane.path("strip", box, closed=True, state="frontier")

    def solve(self, lo: int, hi: int) -> list[int]:
        """Find the closest pair among points lo..hi. Return those points in order of y."""
        plane = self.plane
        self.t.enter("closest", lo=lo, hi=hi)
        if hi - lo < 3:
            # Two or three points: measure every pair.
            for a in range(lo, hi + 1):
                for b in range(a + 1, hi + 1):
                    self.measure(a, b)
            by_y = sorted(range(lo, hi + 1), key=lambda p: (plane.y(p), p))
            self.t.exit()
            return by_y

        # Divide: a vertical line between the two middle points.
        mid = (lo + hi) // 2
        line = (plane.x(mid) + plane.x(mid + 1)) / 2.0
        self.draw_line(line)
        left = self.solve(lo, mid)
        right = self.solve(mid + 1, hi)
        by_y = merge_by_y(plane, left, right)

        # Combine: a closer pair with one point on each side lies within the best distance of the line.
        self.draw_line(line)
        reach = square_root(self.best)
        self.draw_strip(max(line - reach, plane.x(lo)), min(line + reach, plane.x(hi)))
        strip = [p for p in by_y if (plane.x(p) - line) * (plane.x(p) - line) < self.best]
        if len(strip) >= 2:
            plane.mark_all(strip, "active")
            for i in range(len(strip)):
                # Going up the strip, stop at the first point too far above: the rest are farther still.
                for j in range(i + 1, len(strip)):
                    rise = plane.y(strip[j]) - plane.y(strip[i])
                    if rise * rise >= self.best:
                        break
                    self.measure(strip[i], strip[j])
            plane.mark_all(strip, "idle")
        self.t.exit()
        return by_y


def closest_pair(plane: TracedPlane, t: Tracer, count: int) -> tuple[int, int]:
    """Return the closest two of the points 0..count-1, which must be numbered from left to right."""
    search = ClosestPair(plane, t)
    if count >= 2:
        search.solve(0, count - 1)
        plane.path("dividing line", [])
        plane.path("strip", [])
        plane.mark(search.pair[0], "path")
        plane.mark(search.pair[1], "path")
    return search.pair


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    # Sort by x first (by y where x is equal), so that a range of point numbers is a vertical slab.
    for i, (x, y) in enumerate(sorted(input["points"])):
        plane.add(x, y, str(i))
    t.note("Points are numbered left to right. Distances are compared squared, so no square root is needed")
    closest_pair(plane, t, len(input["points"]))
