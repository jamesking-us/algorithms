"""Space-filling curves on a 2^k by 2^k grid. The Z-order (Morton) curve numbers a cell by interleaving the bits
of x and y; the Hilbert curve does the same with a rotation of the quadrant at every level, so that consecutive
cells always touch. A rectangle of cells becomes a set of index ranges along the curve: fewer ranges, fewer
separate reads from a sorted index."""

from algoviz import Tracer

X_BIT, Y_BIT, Z_DIGIT, H_X, H_Y, H_DIGIT = range(6)  # columns of the encoding table


def z_index(x: int, y: int, order: int) -> int:
    """Interleave the bits: x's bits go to the even positions, y's to the odd ones."""
    z = 0
    for b in range(order):
        z |= ((x >> b) & 1) << (2 * b)
        z |= ((y >> b) & 1) << (2 * b + 1)
    return z


def z_cell(z: int, order: int) -> tuple[int, int]:
    """The cell with Z index z: de-interleave the bits."""
    x = 0
    y = 0
    for b in range(order):
        x |= ((z >> (2 * b)) & 1) << b
        y |= ((z >> (2 * b + 1)) & 1) << b
    return x, y


def rotate(s: int, x: int, y: int, rx: int, ry: int) -> tuple[int, int]:
    """Turn a quadrant of side s so that the curve inside it starts and ends where the order above needs it."""
    if ry == 0:
        if rx == 1:
            x = s - 1 - x
            y = s - 1 - y
        x, y = y, x
    return x, y


def hilbert_index(x: int, y: int, order: int, table) -> int:
    """Pick the quadrant from the top bits, add the cells of the quadrants before it, rotate, and repeat.
    With a table, each level's bits and digit are shown in its row."""
    n = 1 << order
    d = 0
    s = n // 2
    level = 0
    while s > 0:
        rx = 1 if x & s else 0
        ry = 1 if y & s else 0
        digit = (3 * rx) ^ ry  # which quarter of the curve, 0 to 3, the cell is in at this level
        if table is not None:
            table.set(level, H_X, rx)
            table.set(level, H_Y, ry)
            table.set(level, H_DIGIT, digit)
        d += s * s * digit
        x, y = rotate(n, x, y, rx, ry)
        s //= 2
        level += 1
    return d


def hilbert_cell(d: int, order: int) -> tuple[int, int]:
    """The cell with Hilbert index d, built up from the lowest level."""
    n = 1 << order
    x = 0
    y = 0
    t = d
    s = 1
    while s < n:
        rx = 1 & (t // 2)
        ry = 1 & (t ^ rx)
        x, y = rotate(s, x, y, rx, ry)
        x += s * rx
        y += s * ry
        t //= 4
        s *= 2
    return x, y


def draw(plane, order: int, hilbert: bool) -> int:
    """Draw the curve four cells at a time. Returns how many of its steps jump to a cell that does not touch."""
    n = 1 << order
    cells = []
    jumps = 0
    for d in range(n * n):
        cell = hilbert_cell(d, order) if hilbert else z_cell(d, order)
        if cells and abs(cell[0] - cells[-1][0]) + abs(cell[1] - cells[-1][1]) > 1:
            jumps += 1
        cells.append(cell)
        if d % 4 == 3 or d == n * n - 1:
            plane.path("curve", [(float(x), float(y)) for x, y in cells], False, "visited")
    return jumps


def ranges(indexes: list[int]) -> list[tuple[int, int]]:
    """Sorted indexes grouped into runs of consecutive numbers."""
    runs: list[tuple[int, int]] = []
    for d in indexes:
        if runs and runs[-1][1] == d - 1:
            runs[-1] = (runs[-1][0], d)
        else:
            runs.append((d, d))
    return runs


def query(plane, box: list[int], order: int, hilbert: bool, t: Tracer) -> int:
    """Turn the rectangle of cells into ranges along the curve, and draw each range. Returns the number of ranges."""
    x1, y1, x2, y2 = box
    plane.path("query", [(x1 - 0.5, y1 - 0.5), (x2 + 0.5, y1 - 0.5), (x2 + 0.5, y2 + 0.5), (x1 - 0.5, y2 + 0.5)],
               True, "frontier")
    indexes = []
    for y in range(y1, y2 + 1):
        for x in range(x1, x2 + 1):
            indexes.append(hilbert_index(x, y, order, None) if hilbert else z_index(x, y, order))
    indexes.sort()
    found = t.symbol_list("Hilbert ranges" if hilbert else "Z ranges")
    runs = ranges(indexes)
    for k, (lo, hi) in enumerate(runs):
        cells = [hilbert_cell(d, order) if hilbert else z_cell(d, order) for d in range(lo, hi + 1)]
        points = [(float(x), float(y)) for x, y in cells]
        if len(points) == 1:
            x, y = points[0]
            points = [(x - 0.25, y), (x + 0.25, y)]  # a range of one cell is drawn as a short stroke
        plane.path(f"range {k + 1}", points, False, "target")
        found.append(f"{lo}-{hi}" if hi > lo else str(lo))
    return len(runs)


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Curve")
    t.legend("frontier", "Query")
    t.legend("target", "Range read")
    order = input["order"]
    n = 1 << order
    px, py = input["point"]
    spec = {"x_min": -0.5, "x_max": n - 0.5, "y_min": -0.5, "y_max": n - 0.5, "x_label": "x", "y_label": "y"}
    z_plane = t.plane("Z-order", spec)
    h_plane = t.plane("Hilbert", spec)
    t.note(f"The grid is {n} by {n}. The Z-order curve visits the cells in the order of their interleaved bits")
    z_jumps = draw(z_plane, order, False)
    t.set("Z jumps", z_jumps)
    t.note("The Hilbert curve visits the same cells, turning each quadrant so that every step is to a neighbour")
    h_jumps = draw(h_plane, order, True)
    t.set("Hilbert jumps", h_jumps)
    z_plane.add(px, py, "P", "diamond")
    h_plane.add(px, py, "P", "diamond")
    table = t.table("encoding", [f"bit {b}" for b in range(order - 1, -1, -1)],
                    ["x", "y", "Z digit", "Hilbert x", "Hilbert y", "Hilbert digit"])
    for level in range(order):
        b = order - 1 - level
        xb = (px >> b) & 1
        yb = (py >> b) & 1
        table.set(level, X_BIT, xb)
        table.set(level, Y_BIT, yb)
        table.set(level, Z_DIGIT, 2 * yb + xb)
    z = z_index(px, py, order)
    t.set("Z index", z)
    t.note(f"P = ({px}, {py}). Its Z index is its digits read top to bottom, two bits each: {z}. The Hilbert digits "
           "come from the same bits after each level's rotation")
    h = hilbert_index(px, py, order, table)
    t.set("Hilbert index", h)
    z_ranges = query(z_plane, input["query"], order, False, t)
    t.set("Z ranges", z_ranges)
    h_ranges = query(h_plane, input["query"], order, True, t)
    t.set("Hilbert ranges", h_ranges)
    x1, y1, x2, y2 = input["query"]
    unit = "range" if z_ranges == 1 else "ranges"
    t.note(f"The query covers {(x2 - x1 + 1) * (y2 - y1 + 1)} cells. Read from an index sorted along the curve, it "
           f"takes {z_ranges} {unit} on the Z curve and {h_ranges} on the Hilbert curve")
