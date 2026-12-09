"""The skyline problem by divide and conquer: outline each half of the buildings, then merge the two outlines.

A skyline is a list of key points (x, height): from x on, until the next key point, the outline
is at that height. It always ends at height 0.
"""

from algoviz import TracedPlane, Tracer


def draw(plane: TracedPlane, name: str, key_points: list[tuple[int, int]], state: str) -> None:
    """Draw a skyline as a staircase: up or down at each key point, then flat to the next one."""
    steps: list[tuple[float, float]] = []
    height = 0
    for x, h in key_points:
        steps.append((x, height))
        steps.append((x, h))
        height = h
    plane.path(name, steps, state=state)


class Skyline:
    """Computes the outline of a row of rectangular buildings and draws each merge on the plane."""

    def __init__(self, plane: TracedPlane, t: Tracer, buildings: list[list[int]]) -> None:
        self.plane = plane
        self.t = t
        self.buildings = buildings

    def outline(self, lo: int, hi: int) -> list[tuple[int, int]]:
        """The skyline of buildings lo..hi."""
        self.t.enter("skyline", lo=lo, hi=hi)
        if lo == hi:
            left, right, height = self.buildings[lo]
            result = [(left, height), (right, 0)]  # one building: up at its left wall, down at its right
        else:
            mid = (lo + hi) // 2
            first = self.outline(lo, mid)
            second = self.outline(mid + 1, hi)
            result = self.merge(first, second)
        self.t.exit()
        return result

    def merge(self, first: list[tuple[int, int]], second: list[tuple[int, int]]) -> list[tuple[int, int]]:
        """Sweep both skylines from left to right. At each key point the outline is the taller of the two."""
        plane = self.plane
        draw(plane, "left skyline", first, "frontier")
        draw(plane, "right skyline", second, "pivot")
        plane.path("merged", [])
        merged: list[tuple[int, int]] = []
        first_height = 0  # the height of each skyline just right of the sweep line
        second_height = 0
        i = 0
        j = 0
        while i < len(first) or j < len(second):
            # The next key point of either skyline; at a shared x, both move on together.
            if j == len(second) or (i < len(first) and first[i][0] < second[j][0]):
                x = first[i][0]
                first_height = first[i][1]
                i += 1
            elif i == len(first) or second[j][0] < first[i][0]:
                x = second[j][0]
                second_height = second[j][1]
                j += 1
            else:
                x = first[i][0]
                first_height = first[i][1]
                second_height = second[j][1]
                i += 1
                j += 1
            plane.path("sweep", [(x, plane.y_min()), (x, plane.y_max())], state="active")
            height = max(first_height, second_height)
            self.t.set("left height", first_height)
            self.t.set("right height", second_height)
            if not merged or merged[-1][1] != height:
                # The outline changes height here: a new key point.
                before = merged[-1][1] if merged else 0
                merged.append((x, height))
                plane.extend("merged", x, before)
                plane.extend("merged", x, height)
        plane.path("sweep", [])
        return merged


def skyline(plane: TracedPlane, t: Tracer, buildings: list[list[int]]) -> list[tuple[int, int]]:
    """Return the key points of the outline of the buildings, each given as [left, right, height]."""
    for k, (left, right, height) in enumerate(buildings):
        outline = [(left, 0), (right, 0), (right, height), (left, height)]
        plane.path(f"building {k}", outline, closed=True, state="rejected")
    if not buildings:
        return []
    result = Skyline(plane, t, buildings).outline(0, len(buildings) - 1)
    plane.path("left skyline", [])
    plane.path("right skyline", [])
    plane.path("merged", [])
    draw(plane, "skyline", result, "path")
    t.set("key points", len(result))
    return result


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("city", input["plane"])
    skyline(plane, t, input["buildings"])
