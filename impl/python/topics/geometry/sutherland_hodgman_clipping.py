"""Sutherland-Hodgman polygon clipping: cut a polygon down to the part inside a convex window.

Clip against one edge of the window at a time. Each pass walks round the polygon and keeps the
part on the inner side of that one line: a vertex inside is kept, and where an edge crosses the
line a new vertex is made at the crossing. The output of one pass is the input of the next.
"""

from algoviz import TracedPlane, Tracer

FAR = 100.0  # how far to extend a window edge each way, to draw the whole line it lies on


def cross(ax: float, ay: float, bx: float, by: float, px: float, py: float) -> float:
    """Positive when p is left of the directed line a -> b, negative when right, zero when on it."""
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax)


def names(labels: list[str], polygon: list[int]) -> str:
    """The polygon's vertices by name, for the variables panel."""
    return " ".join(labels[p] for p in polygon) if polygon else "(empty)"


def positions(plane: TracedPlane, polygon: list[int]) -> list[tuple[float, float]]:
    return [(plane.x(p), plane.y(p)) for p in polygon]


def keep(plane: TracedPlane, t: Tracer, labels: list[str], output: list[int], p: int) -> None:
    """Add point p to the end of this pass's output, and to the line drawn through it."""
    output.append(p)
    if len(output) == 1:
        plane.path("output", [(plane.x(p), plane.y(p))], state="tree")
    else:
        plane.extend("output", plane.x(p), plane.y(p))
    t.set("output", names(labels, output))


def clip_pass(
    plane: TracedPlane,
    t: Tracer,
    labels: list[str],
    corners: int,
    polygon: list[int],
    ax: float,
    ay: float,
    bx: float,
    by: float,
) -> list[int]:
    """Keep the part of the polygon left of the line a -> b. Returns the new polygon's vertices.

    `labels` names every point so far; the first `corners` are the polygon's own corners and
    the rest are crossings, numbered from 1.
    """
    output: list[int] = []
    s = polygon[-1]
    for e in polygon:
        plane.pair(s, e)
        s_side = cross(ax, ay, bx, by, plane.x(s), plane.y(s))
        e_side = cross(ax, ay, bx, by, plane.x(e), plane.y(e))
        if (s_side >= 0) != (e_side >= 0):
            # The edge s -> e crosses the line: make a vertex where it does.
            x = plane.x(s) + (plane.x(e) - plane.x(s)) * s_side / (s_side - e_side)
            y = plane.y(s) + (plane.y(e) - plane.y(s)) * s_side / (s_side - e_side)
            labels.append(str(len(labels) - corners + 1))
            crossing = plane.add(x, y, labels[-1], "diamond")
            keep(plane, t, labels, output, crossing)
        if e_side >= 0:  # e is inside, or on the line: keep it
            plane.mark(e, "done")
            keep(plane, t, labels, output, e)
        else:
            plane.mark(e, "rejected")
        s = e
    return output


def sutherland_hodgman(
    plane: TracedPlane, t: Tracer, labels: list[str], polygon: list[int], window: list[tuple[float, float]]
) -> list[int]:
    """Clip the polygon against each edge of the convex window, given counter-clockwise. Returns what is left."""
    corners = len(labels)
    for i in range(len(window)):
        ax, ay = window[i]
        bx, by = window[(i + 1) % len(window)]
        far_a = (ax - FAR * (bx - ax), ay - FAR * (by - ay))
        far_b = (bx + FAR * (bx - ax), by + FAR * (by - ay))
        plane.path("clip line", [far_a, far_b], state="pivot")
        t.set("input", names(labels, polygon))
        t.set("output", names(labels, []))
        polygon = clip_pass(plane, t, labels, corners, polygon, ax, ay, bx, by)
        plane.path("output", [])
        if not polygon:
            plane.path("polygon", [])
            t.note("Nothing is left: the polygon and the window do not overlap.")
            break
        plane.path("polygon", positions(plane, polygon), closed=True, state="active")
    plane.path("clip line", [])
    if polygon:
        plane.path("polygon", positions(plane, polygon), closed=True, state="done")
    return polygon


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Window")
    t.legend("pivot", "Clip line")
    t.legend("active", "Polygon")
    t.legend("tree", "Output of this pass")
    t.legend("done", "Inside")
    t.legend("rejected", "Outside")
    plane = t.plane("plane", input["plane"])
    window = [(float(x), float(y)) for x, y in input["window"]]
    plane.path("window", window, closed=True, state="target")
    labels = [chr(ord("A") + i) for i in range(len(input["polygon"]))]
    polygon = [plane.add(float(x), float(y), labels[i]) for i, (x, y) in enumerate(input["polygon"])]
    plane.path("polygon", positions(plane, polygon), closed=True, state="active")
    sutherland_hodgman(plane, t, labels, polygon, window)
