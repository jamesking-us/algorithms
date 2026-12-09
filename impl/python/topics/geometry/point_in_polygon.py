"""Point in polygon by ray casting: shoot a ray to the right and count the edges it crosses."""

from algoviz import TracedPlane, Tracer


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def inside(plane: TracedPlane, t: Tracer, polygon: list[tuple[float, float]], point: int) -> bool:
    """Is the point inside the polygon? `polygon` lists the corners in order; the last joins the first.

    A point exactly on the boundary may be reported either way.
    """
    x = plane.x(point)
    y = plane.y(point)
    plane.path("ray", [(x, y), (plane.x_max(), y)], state="active")
    crossings = 0
    marks = []
    t.set("crossings", crossings)
    for i in range(len(polygon)):
        ax, ay = polygon[i]
        bx, by = polygon[(i + 1) % len(polygon)]
        plane.path("edge", [(ax, ay), (bx, by)], state="frontier")
        # The half-open rule: an end exactly level with the point counts as below it. An edge then
        # meets the ray's line only if exactly one of its ends is above, and a level edge never does.
        if (ay > y) != (by > y):
            # Where the edge is level with the point. It is a crossing if that is to the right.
            level_x = ax + (y - ay) * (bx - ax) / (by - ay)
            if level_x > x:
                crossings += 1
                marks.append(plane.add(level_x, y, shape="diamond"))
                t.set("crossings", crossings)
    # Each crossing passes from inside to outside or back, and far to the right is outside.
    odd = crossings % 2 == 1
    plane.mark(point, "done" if odd else "rejected")
    if marks:
        plane.remove_all(marks)
    return odd


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    polygon = [(x, y) for x, y in input["polygon"]]
    plane.path("polygon", polygon, closed=True)
    for i, (x, y) in enumerate(input["queries"]):
        inside(plane, t, polygon, plane.add(x, y, name(i)))
    plane.path("edge", [])
    plane.path("ray", [])
