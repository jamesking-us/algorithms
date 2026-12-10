"""Z-buffer rasterization: draw overlapping triangles in any order and let each pixel keep the nearest.

Besides the colour of every pixel, keep its depth: how far away the surface drawn there is.
To draw a triangle, find the pixels whose centres it covers and, for each one, work out the
triangle's depth there. Paint the pixel only if that depth is nearer than the one stored.
"""

from algoviz import TracedGrid, TracedPlane, Tracer

STATES = ("frontier", "active", "tree", "pivot", "target")  # the colour of each triangle in turn

Vertex = tuple[float, float, float]


def edge(ax: float, ay: float, bx: float, by: float, px: float, py: float) -> float:
    """Twice the signed area of the triangle a, b, p: positive when p is to the left of the line a -> b."""
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax)


def draw_triangle(
    depth: TracedGrid, colour: TracedGrid, t: Tracer, name: str, state: str, corners: list[Vertex]
) -> tuple[int, int]:
    """Rasterize one triangle into the buffers. Returns how many pixels it painted and how many were hidden."""
    (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = corners
    area = edge(x0, y0, x1, y1, x2, y2)
    if area < 0:  # listed clockwise: swap two corners so that "inside" means left of every edge
        x1, y1, z1, x2, y2, z2 = x2, y2, z2, x1, y1, z1
        area = -area
    if area == 0:
        return 0, 0  # seen edge-on: it covers no area
    rows, cols = depth.rows(), depth.cols()
    left = max(int(min(x0, x1, x2)), 0)
    right = min(int(max(x0, x1, x2)), cols - 1)
    bottom = max(int(min(y0, y1, y2)), 0)
    top = min(int(max(y0, y1, y2)), rows - 1)

    painted = hidden = 0
    for py in range(top, bottom - 1, -1):
        for px in range(left, right + 1):
            cx, cy = px + 0.5, py + 0.5  # the pixel's centre
            w0 = edge(x1, y1, x2, y2, cx, cy)
            w1 = edge(x2, y2, x0, y0, cx, cy)
            w2 = edge(x0, y0, x1, y1, cx, cy)
            if w0 < 0 or w1 < 0 or w2 < 0:
                continue  # the centre is outside the triangle
            # The weights say how near the centre is to each corner; they blend the corners' depths.
            z = (w0 * z0 + w1 * z1 + w2 * z2) / area
            r = rows - 1 - py
            stored = depth.get_real(r, px)
            if z < stored:
                depth.set_real(r, px, z)
                colour.set_text(r, px, name)
                colour.mark(r, px, state)
                painted += 1
            else:
                hidden += 1
    t.set("painted", painted)
    t.set("hidden", hidden)
    return painted, hidden


def run(input: dict, t: Tracer) -> None:
    width, height, far = input["width"], input["height"], input["far"]
    rows = [str(y) for y in range(height - 1, -1, -1)]
    cols = [str(x) for x in range(width)]
    scene = t.plane("scene", {"x_min": 0, "x_max": width, "y_min": 0, "y_max": height})
    triangles = input["triangles"]
    for k, corners in enumerate(triangles):
        name = chr(ord("A") + k)
        state = STATES[k % len(STATES)]
        t.legend(state, f"Triangle {name}")
        scene.path(name, [(x, y) for x, y, _ in corners], closed=True, state=state)
        centre = scene.add((corners[0][0] + corners[1][0] + corners[2][0]) / 3.0,
                           (corners[0][1] + corners[1][1] + corners[2][1]) / 3.0, name, "diamond")
        scene.mark(centre, state)
    # Every pixel starts as far away as anything can be, with no colour.
    depth = t.grid("depth", {"values": [[far] * width for _ in range(height)], "row_labels": rows, "col_labels": cols})
    colour = t.table("colour", rows, cols)
    for k, corners in enumerate(triangles):
        name = chr(ord("A") + k)
        t.note(f"Draw triangle {name}")
        draw_triangle(depth, colour, t, name, STATES[k % len(STATES)], [(x, y, z) for x, y, z in corners])
