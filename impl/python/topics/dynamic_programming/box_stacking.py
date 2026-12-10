"""Box stacking: the tallest stack of boxes, each base strictly smaller in both directions than the one below.

Every box may be used in any of its three rotations, as often as wanted. Sort the rotations by base,
widest first, and the problem becomes a longest increasing subsequence weighted by height.
"""

from algoviz import TracedGrid, Tracer

HEIGHT, WIDTH, DEPTH, BEST = 0, 1, 2, 3  # the columns of the table


def rotations(boxes: list[list[int]]) -> list[tuple[int, int, int, str]]:
    """Each box three ways up: (height, width, depth, name) with width <= depth, widest base first.
    The rotations of box A are called A1, A2 and A3."""
    found = []
    for b, (x, y, z) in enumerate(boxes):
        for r, (height, p, q) in enumerate(((x, y, z), (y, x, z), (z, x, y))):
            found.append((height, min(p, q), max(p, q), f"{chr(ord('A') + b)}{r + 1}"))
    # Stable: rotations with the same base keep the order in which they were made.
    return sorted(found, key=lambda r: (-r[1], -r[2]))


def box_stacking(table: TracedGrid, t: Tracer) -> list[int]:
    """Fill in the tallest stack with each rotation on top. Return the rows of a tallest stack, bottom first."""
    n = table.rows()
    below = [-1] * n  # the rotation under row i in its tallest stack, or -1 if it stands on the floor
    for i in range(n):
        height = table.get(i, HEIGHT)
        width = table.get(i, WIDTH)
        depth = table.get(i, DEPTH)
        best = height  # on the floor
        for j in range(i):  # only rows above have a wider base
            below_width = table.get(j, WIDTH)
            below_depth = table.get(j, DEPTH)
            if below_width > width and below_depth > depth:
                candidate = table.get(j, BEST) + height  # on top of the best stack ending in rotation j
                if candidate > best:
                    best = candidate
                    below[i] = j
        table.set(i, BEST, best)

    top = 0
    for i in range(1, n):
        if table.value(i, BEST) > table.value(top, BEST):
            top = i
    t.set("tallest", table.value(top, BEST))

    stack = []
    k = top
    while k != -1:
        for c in range(4):
            table.mark(k, c, "path")
        stack.append(k)
        k = below[k]
    stack.reverse()
    return stack


def draw(table: TracedGrid, names: list[str], stack: list[int], t: Tracer) -> None:
    """Draw the stack from the side: each box as a rectangle as wide as its base, centred."""
    reach = table.value(stack[0], WIDTH) // 2 + 1  # the bottom box is the widest
    plane = t.plane("stack", {"x_min": -reach, "x_max": reach, "y_min": 0, "y_max": table.value(stack[-1], BEST),
                              "x_label": "width", "y_label": "height"})
    floor = 0
    for k in stack:
        half = table.value(k, WIDTH) / 2
        top = floor + table.value(k, HEIGHT)
        plane.path(names[k], [(-half, floor), (half, floor), (half, top), (-half, top)], True, "path")
        floor = top


def run(input: dict, t: Tracer) -> None:
    found = rotations(input["boxes"])
    names = [name for _, _, _, name in found]
    table = t.grid("boxes", {
        "values": [[h, w, d, None] for h, w, d, _ in found],
        "row_labels": names,
        "col_labels": ["height", "width", "depth", "tallest stack"],
    })
    stack = box_stacking(table, t)
    draw(table, names, stack, t)
