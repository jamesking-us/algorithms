"""Bentley-Ottmann: every crossing among line segments, found by sweeping a vertical line from left to right.

Everything is exact. Endpoints are whole numbers, and a crossing's x is kept as a fraction
num / den, so events are ordered by cross-multiplying integers. Floating point is used only
to tell the plane where to draw.
"""

from algoviz import TracedPlane, Tracer

LEFT, CROSSING, RIGHT = 0, 1, 2


def name(i: int) -> str:
    """Segment names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def orient(ax: int, ay: int, bx: int, by: int, cx: int, cy: int) -> int:
    """Positive when a -> b -> c turns left, negative when it turns right."""
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)


class Event:
    """Something happens where the sweep line reaches x = num / den (den > 0)."""

    def __init__(self, num: int, den: int, kind: int, a: int, b: int, point: int) -> None:
        self.num = num
        self.den = den
        self.kind = kind
        self.a = a  # the segment; for a crossing, the one that is lower just before it
        self.b = b  # for a crossing, the one that is higher just before it
        self.point = point  # the point in the plane that marks it


class Sweep:
    """Segments in general position: none vertical, no shared endpoints, no endpoint on another
    segment, no three through one point, and no two events at the same x."""

    def __init__(self, t: Tracer, plane: TracedPlane, segments: list[list[int]]) -> None:
        self.t = t
        self.plane = plane
        self.seg = segments  # x1, y1, x2, y2 with x1 < x2
        self.status: list[int] = []  # the segments the sweep line cuts, from bottom to top
        self.events: list[Event] = []  # in increasing x: the sweep takes the first
        self.known = [[False] * len(segments) for _ in segments]  # crossings already scheduled
        self.tested = 0
        self.crossings: list[tuple[int, int]] = []

    # -- exact comparisons ---------------------------------------------------------

    def lower(self, s: int, u: int, num: int, den: int) -> bool:
        """Is segment s below segment u where the sweep line is, at x = num / den?"""
        # On segment s, y = y1 + (x - x1) * dy / dx = (y1 * dx * den + (num - x1 * den) * dy) / (dx * den).
        x1, y1, x2, y2 = self.seg[s]
        s_num = y1 * (x2 - x1) * den + (num - x1 * den) * (y2 - y1)
        s_den = (x2 - x1) * den
        x1, y1, x2, y2 = self.seg[u]
        u_num = y1 * (x2 - x1) * den + (num - x1 * den) * (y2 - y1)
        u_den = (x2 - x1) * den
        return s_num * u_den < u_num * s_den

    def schedule(self, event: Event) -> None:
        """Put an event into the queue, keeping it ordered by x."""
        i = len(self.events)
        while i > 0 and event.num * self.events[i - 1].den < self.events[i - 1].num * event.den:
            i -= 1
        self.events.insert(i, event)

    # -- the sweep -----------------------------------------------------------------

    def run(self, left_points: list[int], right_points: list[int]) -> list[tuple[int, int]]:
        for s in range(len(self.seg)):
            self.schedule(Event(self.seg[s][0], 1, LEFT, s, -1, left_points[s]))
            self.schedule(Event(self.seg[s][2], 1, RIGHT, s, -1, right_points[s]))
        while self.events:
            event = self.events.pop(0)
            self.plane.path("sweep", [(event.num / event.den, self.plane.y_min()),
                                      (event.num / event.den, self.plane.y_max())], state="pivot")
            if event.kind == LEFT:
                self.arrive(event)
            elif event.kind == RIGHT:
                self.leave(event)
            else:
                self.cross(event)
        self.plane.path("sweep", [])
        return self.crossings

    def arrive(self, event: Event) -> None:
        """A segment starts: put it in its place in the status and test it against its two new neighbours."""
        s = event.a
        self.plane.mark(event.point, "visited")
        i = 0
        while i < len(self.status) and self.lower(self.status[i], s, event.num, event.den):
            i += 1
        self.status.insert(i, s)
        self.draw(s, "active")
        self.show_status()
        if i > 0:
            self.test(self.status[i - 1], s, event)
        if i + 1 < len(self.status):
            self.test(s, self.status[i + 1], event)

    def leave(self, event: Event) -> None:
        """A segment ends: its two neighbours become neighbours of each other, so test them."""
        s = event.a
        self.plane.mark(event.point, "visited")
        i = self.status.index(s)
        self.status.pop(i)
        self.draw(s, "done")
        self.show_status()
        if 0 < i < len(self.status):
            self.test(self.status[i - 1], self.status[i], event)

    def cross(self, event: Event) -> None:
        """Two neighbours cross: report it, swap them, and test each against its new neighbour."""
        a, b = event.a, event.b
        self.plane.mark(event.point, "path")
        self.crossings.append((a, b))
        self.t.set("crossings", len(self.crossings))
        i = self.status.index(a)
        self.status[i] = b
        self.status[i + 1] = a
        self.show_status()
        if i > 0:
            self.test(self.status[i - 1], b, event)
        if i + 2 < len(self.status):
            self.test(a, self.status[i + 2], event)

    def test(self, s: int, u: int, now: Event) -> None:
        """Segments s (below) and u (above) have just become neighbours. Do they cross ahead of the sweep?"""
        self.tested += 1
        self.t.set("pairs tested", self.tested)
        self.draw(s, "frontier")
        self.draw(u, "frontier")
        ax, ay, bx, by = self.seg[s]
        cx, cy, dx, dy = self.seg[u]
        # They cross when each segment's ends lie on opposite sides of the other one.
        crossing = ((orient(ax, ay, bx, by, cx, cy) > 0) != (orient(ax, ay, bx, by, dx, dy) > 0)
                    and (orient(cx, cy, dx, dy, ax, ay) > 0) != (orient(cx, cy, dx, dy, bx, by) > 0))
        if crossing and not self.known[s][u]:
            # The crossing is at (ax, ay) + t (bx - ax, by - ay) with t = cross(c - a, d - c) / cross(b - a, d - c).
            den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx)
            t_num = (cx - ax) * (dy - cy) - (cy - ay) * (dx - cx)
            x_num = ax * den + (bx - ax) * t_num
            y_num = ay * den + (by - ay) * t_num
            if den < 0:
                den, x_num, y_num = -den, -x_num, -y_num
            # Only a crossing to the right of the sweep line is news: those to the left are done.
            if x_num * now.den > now.num * den:
                self.known[s][u] = self.known[u][s] = True
                point = self.plane.add(x_num / den, y_num / den, None, "diamond")
                self.plane.mark(point, "frontier")
                self.schedule(Event(x_num, den, CROSSING, s, u, point))
        self.draw(s, "active")
        self.draw(u, "active")

    # -- drawing -------------------------------------------------------------------

    def draw(self, s: int, state: str | None) -> None:
        x1, y1, x2, y2 = self.seg[s]
        self.plane.path(name(s), [(x1, y1), (x2, y2)], state=state)

    def show_status(self) -> None:
        self.t.set("status", ", ".join(name(s) for s in self.status) if self.status else "empty")


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    segments = []
    for x1, y1, x2, y2 in input["segments"]:
        segments.append([x1, y1, x2, y2] if x1 < x2 else [x2, y2, x1, y1])
    left_points = []
    right_points = []
    for s, (x1, y1, x2, y2) in enumerate(segments):
        left_points.append(plane.add(x1, y1, name(s)))
        right_points.append(plane.add(x2, y2))
    sweep = Sweep(t, plane, segments)
    for s in range(len(segments)):
        sweep.draw(s, None)
    t.set("brute force", len(segments) * (len(segments) - 1) // 2)
    t.set("pairs tested", 0)
    t.set("crossings", 0)
    sweep.run(left_points, right_points)
