"""Scanline polygon fill: paint a polygon row by row, between the edges that cross each row.

An edge table files every edge under the lowest row it reaches. Sweeping up the rows, edges
join the active edge list when their row comes and leave it after their top. Sorted by where
they cross the row, the active edges pair up: the pixels between the first and second are
inside, between the third and fourth, and so on. Each edge's crossing moves by a fixed step
from one row to the next, kept as an exact fraction in integers.
"""

from algoviz import TracedBuckets, TracedGrid, Tracer

LABELS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"


def edge_name(i: int, n: int) -> str:
    """Edge i of an n-cornered polygon runs from corner i to the next corner, so AB, BC, ..., and back to A."""
    return LABELS[i] + LABELS[(i + 1) % n]


def ceil_div(a: int, b: int) -> int:
    """The smallest integer at least a / b, for a >= 0 and b > 0."""
    return (a + b - 1) // b


def build_edge_table(table: TracedBuckets, polygon: list[list[int]], y_low: int) -> list[list[int]]:
    """File every edge that is not horizontal under its lowest row. Returns them as [y_max, num, dy, dx]:
    the edge crosses row y at x = num / dy, and num grows by dx from one row to the next."""
    edges = []
    n = len(polygon)
    for i in range(n):
        (xa, ya), (xb, yb) = polygon[i], polygon[(i + 1) % n]
        if ya > yb:
            xa, ya, xb, yb = xb, yb, xa, ya
        edges.append([yb, xa * (yb - ya), yb - ya, xb - xa])
        if ya != yb:
            table.put(ya - y_low, i, label=edge_name(i, n))
    return edges


def comes_before(edges: list[list[int]], a: int, b: int) -> bool:
    """Does edge a cross the row left of edge b? Ties go to the edge that leans further left, then the first."""
    _, num_a, dy_a, dx_a = edges[a]
    _, num_b, dy_b, dx_b = edges[b]
    if num_a * dy_b != num_b * dy_a:
        return num_a * dy_b < num_b * dy_a
    if dx_a * dy_b != dx_b * dy_a:
        return dx_a * dy_b < dx_b * dy_a
    return a < b


def scanline_fill(
    pixels: TracedGrid, table: TracedBuckets, active_edges: TracedGrid, t: Tracer, polygon: list[list[int]]
) -> int:
    """Fill the polygon with the even-odd rule. A pixel is filled when its centre is inside, or on a
    left or bottom edge. Returns the number of pixels filled."""
    n = len(polygon)
    y_low = min(y for _, y in polygon)
    y_high = max(y for _, y in polygon)
    edges = build_edge_table(table, polygon, y_low)
    rows = [-1] * n  # each edge's row in the active edges table; horizontal edges have none
    count = 0
    for i in range(n):
        if edges[i][2] != 0:
            rows[i] = count
            count += 1
    active: list[int] = []
    filled = 0
    for y in range(y_low, y_high):
        t.set("y", y)
        # Edges whose lowest row this is join the active list.
        bucket = y - y_low
        while table.size(bucket) > 0:
            i = table.peek_key(bucket, 0)
            table.remove(bucket, 0)
            active.append(i)
            y_max, num, dy, dx = edges[i]
            active_edges.set_real(rows[i], 0, num / dy)
            active_edges.set_real(rows[i], 1, dx / dy)
            active_edges.set(rows[i], 2, y_max)
        # Keep the list sorted by where each edge crosses this row (insertion sort: it is nearly sorted).
        for k in range(1, len(active)):
            j = k
            while j > 0 and comes_before(edges, active[j], active[j - 1]):
                active[j], active[j - 1] = active[j - 1], active[j]
                j -= 1
        t.set("active edges", " ".join(edge_name(i, n) for i in active))
        # Fill between the first and second crossing, the third and fourth, and so on.
        r = pixels.rows() - 1 - y
        for k in range(0, len(active) - 1, 2):
            left, right = edges[active[k]], edges[active[k + 1]]
            active_edges.mark(rows[active[k]], 0, "active")
            active_edges.mark(rows[active[k + 1]], 0, "active")
            for x in range(ceil_div(left[1], left[2]), ceil_div(right[1], right[2])):
                pixels.mark(r, x, "done")
                filled += 1
            active_edges.mark(rows[active[k]], 0, "idle")
            active_edges.mark(rows[active[k + 1]], 0, "idle")
        # Edges whose top is the next row leave; the others step their crossing along.
        still = []
        for i in active:
            if edges[i][0] == y + 1:
                active_edges.clear(rows[i], 0)
                active_edges.clear(rows[i], 1)
                active_edges.clear(rows[i], 2)
                active_edges.mark(rows[i], 0, "rejected")
            else:
                edges[i][1] += edges[i][3]
                active_edges.set_real(rows[i], 0, edges[i][1] / edges[i][2])
                still.append(i)
        active = still
    t.set("filled", filled)
    return filled


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Corner")
    t.legend("done", "Filled")
    t.legend("active", "Span ends")
    t.legend("rejected", "Finished")
    width, height = input["width"], input["height"]
    polygon = input["polygon"]
    n = len(polygon)
    pixels = t.table("pixels", [str(y) for y in range(height - 1, -1, -1)], [str(x) for x in range(width)])
    for x, y in polygon:
        pixels.mark(height - 1 - y, x, "target")
    y_low = min(y for _, y in polygon)
    y_high = max(y for _, y in polygon)
    table = t.buckets("edge table", y_high - y_low, [f"y={y}" for y in range(y_low, y_high)])
    names = [edge_name(i, n) for i in range(n) if polygon[i][1] != polygon[(i + 1) % n][1]]
    active_edges = t.table("active edges", names, ["x", "dx/dy", "y max"])
    scanline_fill(pixels, table, active_edges, t, polygon)
