"""Cohen-Sutherland line clipping: cut a segment down to the part inside a rectangle.

Each end gets a four-bit outcode saying which of the rectangle's four lines it lies beyond.
Two zero codes mean the whole segment is inside; a bit the two codes share means both ends are
beyond the same line, so the whole segment is outside. Otherwise move one outside end to where
the segment crosses one of the lines it is beyond, and look at the codes again.
"""

from algoviz import TracedGrid, TracedPlane, Tracer

TOP, BOTTOM, RIGHT, LEFT = 8, 4, 2, 1
EDGES = ((TOP, "top"), (BOTTOM, "bottom"), (RIGHT, "right"), (LEFT, "left"))


def outcode(window: list[float], x: float, y: float) -> int:
    """Which of the window's four lines the point (x, y) is beyond. A point on a line is not beyond it."""
    x_min, y_min, x_max, y_max = window
    code = 0
    if y > y_max:
        code |= TOP
    elif y < y_min:
        code |= BOTTOM
    if x > x_max:
        code |= RIGHT
    elif x < x_min:
        code |= LEFT
    return code


def show_code(codes: TracedGrid, row: int, code: int) -> None:
    """Write an outcode into its row of the table, one bit per column."""
    for c, (bit, _) in enumerate(EDGES):
        codes.set(row, c, 1 if code & bit else 0)


def clip(
    plane: TracedPlane, codes: TracedGrid, t: Tracer, window: list[float], p: int, q: int, k: int
) -> tuple[float, float, float, float] | None:
    """Clip segment k, between points p and q. Returns the part inside the window, or None if there is none."""
    x_min, y_min, x_max, y_max = window
    x0, y0, x1, y1 = plane.x(p), plane.y(p), plane.x(q), plane.y(q)
    start_x0, start_y0, start_x1, start_y1 = x0, y0, x1, y1
    code0 = outcode(window, x0, y0)
    show_code(codes, 0, code0)
    code1 = outcode(window, x1, y1)
    show_code(codes, 1, code1)
    while True:
        if code0 | code1 == 0:
            t.note("Both outcodes are 0000: the whole segment is inside. Keep it.")
            plane.path(f"segment {k}", [(x0, y0), (x1, y1)], state="done")
            plane.mark_all([p, q], "done")
            return x0, y0, x1, y1
        if code0 & code1 != 0:
            t.note("The outcodes share a bit: both ends are beyond the same line. Nothing is inside.")
            plane.path(f"segment {k}", [(x0, y0), (x1, y1)], state="rejected")
            plane.mark_all([p, q], "rejected")
            return None
        # At least one end is outside, and the segment may still cross the window: move that end
        # to where the segment crosses the first line its code says it is beyond.
        row = 0 if code0 != 0 else 1
        code = code0 if code0 != 0 else code1
        if code & TOP:
            column, x, y = 0, x0 + (x1 - x0) * (y_max - y0) / (y1 - y0), y_max
            line = [(plane.x_min(), y_max), (plane.x_max(), y_max)]
        elif code & BOTTOM:
            column, x, y = 1, x0 + (x1 - x0) * (y_min - y0) / (y1 - y0), y_min
            line = [(plane.x_min(), y_min), (plane.x_max(), y_min)]
        elif code & RIGHT:
            column, x, y = 2, x_max, y0 + (y1 - y0) * (x_max - x0) / (x1 - x0)
            line = [(x_max, plane.y_min()), (x_max, plane.y_max())]
        else:
            column, x, y = 3, x_min, y0 + (y1 - y0) * (x_min - x0) / (x1 - x0)
            line = [(x_min, plane.y_min()), (x_min, plane.y_max())]
        t.set("clip against", EDGES[column][1])
        codes.mark(row, column, "pivot")
        plane.path("clip line", line, state="pivot")
        # Everything from the original end to the crossing is outside: grey it out, then move the end.
        if row == 0:
            plane.path(f"piece cut off at P{k}", [(start_x0, start_y0), (x, y)], state="rejected")
            plane.move(p, x, y)
            x0, y0 = x, y
            code0 = outcode(window, x0, y0)
        else:
            plane.path(f"piece cut off at Q{k}", [(start_x1, start_y1), (x, y)], state="rejected")
            plane.move(q, x, y)
            x1, y1 = x, y
            code1 = outcode(window, x1, y1)
        plane.path(f"segment {k}", [(x0, y0), (x1, y1)], state="active")
        plane.path("clip line", [])
        codes.mark(row, column, "idle")
        show_code(codes, row, code0 if row == 0 else code1)


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Window")
    t.legend("pivot", "Clip line")
    t.legend("active", "Being clipped")
    t.legend("done", "Kept")
    t.legend("rejected", "Cut off")
    plane = t.plane("plane", input["plane"])
    window = [float(v) for v in input["window"]]
    x_min, y_min, x_max, y_max = window
    plane.path(
        "window",
        [(x_min, y_min), (x_max, y_min), (x_max, y_max), (x_min, y_max)],
        closed=True,
        state="target",
    )
    codes = t.table("outcodes", ["P", "Q"], [edge for _, edge in EDGES])
    for k, (x0, y0, x1, y1) in enumerate(input["segments"], start=1):
        p = plane.add(float(x0), float(y0), f"P{k}")
        q = plane.add(float(x1), float(y1), f"Q{k}")
        plane.path(f"segment {k}", [(plane.x(p), plane.y(p)), (plane.x(q), plane.y(q))], state="active")
        clip(plane, codes, t, window, p, q, k)
