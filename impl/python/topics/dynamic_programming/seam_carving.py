"""Seam carving: make an image narrower by removing, one at a time, the connected top-to-bottom path of
pixels that carries the least energy.

The energy of a pixel is how much the image changes across it: the difference between its left and right
neighbours plus the difference between the ones above and below. A vertical seam takes one pixel from each
row, each within one column of the one above. cost[r][c], the least energy of a seam from the top row down
to pixel (r, c), is its own energy plus the smallest of the three costs above it. The cheapest cell of the
bottom row ends the best seam; following the choices back up gives the seam, and every row closes the gap.
"""

from algoviz import TracedGrid, TracedPlane, Tracer

GONE = 0  # the grey level shown where removed columns used to be
SHARP = 3  # field samples along each side of a pixel, so that pixels show as blocks


def energy(image: list[list[int]], r: int, c: int) -> int:
    """How much the image changes across pixel (r, c); at an edge the pixel stands in for its missing neighbour."""
    h, w = len(image), len(image[0])
    left, right = image[r][max(c - 1, 0)], image[r][min(c + 1, w - 1)]
    up, down = image[max(r - 1, 0)][c], image[min(r + 1, h - 1)][c]
    return abs(right - left) + abs(down - up)


def above(cost: TracedGrid, r: int, c: int, w: int) -> int:
    """The column, of c - 1, c and c + 1 in the row above, with the least cost. Ties go to c, then to the left."""
    best = c
    if c > 0 and cost.value(r - 1, c - 1) < cost.value(r - 1, best):
        best = c - 1
    if c + 1 < w and cost.value(r - 1, c + 1) < cost.value(r - 1, best):
        best = c + 1
    return best


def find_seam(energies: list[list[int]], cost: TracedGrid) -> list[int]:
    """Fill the cost table for the current width and return the cheapest seam's column in every row."""
    h, w = len(energies), len(energies[0])
    for c in range(w):
        cost.set(0, c, energies[0][c])
    for r in range(1, h):
        for c in range(w):
            cost.set(r, c, energies[r][c] + cost.value(r - 1, above(cost, r, c, w)))
    end = 0
    for c in range(1, w):
        if cost.value(h - 1, c) < cost.value(h - 1, end):
            end = c
    seam = [0] * h
    seam[h - 1] = end
    for r in range(h - 1, 0, -1):
        seam[r - 1] = above(cost, r, seam[r], w)
    return seam


def show(plane: TracedPlane, image: list[list[int]], width: int, hi: int) -> None:
    """Colour the plane with the image, row 0 along the top, each pixel a square block; columns removed
    so far show as GONE."""
    h, w = len(image), len(image[0])

    def shade(x: float, y: float) -> int:
        r, c = h - 1 - min(h - 1, int(y + 0.5)), min(width - 1, int(x + 0.5))
        return image[r][c] if c < w else GONE

    plane.set_field(SHARP * width, SHARP * h, shade, lo=0, hi=hi)


def seam_carving(image: list[list[int]], seams: int, picture: TracedPlane, heat: TracedPlane, cost: TracedGrid,
                 t: Tracer) -> list[list[int]]:
    """Remove `seams` seams from the image, showing each. Returns, for every row, the original columns removed."""
    h, width = len(image), len(image[0])
    original = [list(range(width)) for _ in range(h)]  # where each remaining pixel started
    removed: list[list[int]] = [[] for _ in range(h)]
    hottest = 0
    for k in range(1, seams + 1):
        w = len(image[0])
        energies = [[energy(image, r, c) for c in range(w)] for r in range(h)]
        if k == 1:
            hottest = max(max(row) for row in energies)
        show(heat, energies, width, hottest)
        seam = find_seam(energies, cost)
        for r in range(h):
            cost.mark(r, seam[r], "path")
        line = [(seam[r], h - 1 - r) for r in range(h)]
        heat.path("seam", line, state="path")
        picture.path("seam", line, state="path")
        total = cost.value(h - 1, seam[h - 1])
        t.set("seam energy", total)
        t.note(f"Seam {k} costs {total}: remove its pixel from every row")
        for r in range(h):
            removed[r].append(original[r][seam[r]])
            del image[r][seam[r]]
            del original[r][seam[r]]
            cost.mark(r, seam[r], "idle")
            cost.clear(r, w - 1)
        picture.path("seam", [])
        heat.path("seam", [])
        show(picture, image, width, 9)
        picture.path("removed", [(w - 1.5, -0.5), (width - 0.5, -0.5), (width - 0.5, h - 0.5), (w - 1.5, h - 0.5)],
                     state="rejected", fill=True)
    return removed


def cheapest_columns(energies: list[list[int]], count: int) -> list[int]:
    """The `count` columns whose energies add up to least, ties to the left, in left-to-right order."""
    totals = [sum(row[c] for row in energies) for c in range(len(energies[0]))]
    chosen: list[int] = []
    for _ in range(count):
        pick = -1
        for c in range(len(totals)):
            if c not in chosen and (pick < 0 or totals[c] < totals[pick]):
                pick = c
        chosen.append(pick)
    return sorted(chosen)


def lost(energies: list[list[int]], removed: list[list[int]]) -> int:
    """The energy, in the original image, of the pixels removed."""
    return sum(energies[r][c] for r in range(len(energies)) for c in removed[r])


def run(input: dict, t: Tracer) -> None:
    t.legend("path", "Seam")
    t.legend("rejected", "Removed")
    start = [list(row) for row in input["image"]]
    h, width = len(start), len(start[0])
    seams = input["seams"]
    spec = {"x_min": -0.5, "x_max": width - 0.5, "y_min": -0.5, "y_max": h - 0.5}
    picture = t.plane("picture", spec)
    heat = t.plane("energy", spec)
    cost = t.table("cost", [str(r) for r in range(h)], [str(c) for c in range(width)])
    show(picture, start, width, 9)
    image = [row[:] for row in start]
    carved = seam_carving(image, seams, picture, heat, cost, t)

    # Compare with two ways that ignore the picture's content: crop the right edge, or drop whole columns.
    energies = [[energy(start, r, c) for c in range(width)] for r in range(h)]
    columns = cheapest_columns(energies, seams)
    cropped = [list(range(width - seams, width)) for _ in range(h)]
    dropped = [columns[:] for _ in range(h)]
    t.set("energy lost by cropping", lost(energies, cropped))
    t.set("energy lost by dropping columns", lost(energies, dropped))
    t.set("energy lost by seams", lost(energies, carved))
    narrow = width - seams
    kept = [[[start[r][c] for c in range(width) if c not in gone[r]] for r in range(h)]
            for gone in (cropped, dropped, carved)]
    across = 3 * narrow + 2  # three pictures with a column between each
    side = t.plane("crop, columns, seams", {"x_min": -0.5, "x_max": across - 0.5, "y_min": -2.5, "y_max": h - 0.5})

    def compared(x: float, y: float) -> int:
        c, row = min(across - 1, int(x + 0.5)), min(h + 1, int(y + 2.5))  # rows 0 and 1 are blank, for the names
        if row < 2 or c % (narrow + 1) == narrow:
            return GONE
        return kept[c // (narrow + 1)][h + 1 - row][c % (narrow + 1)]

    side.set_field(SHARP * across, SHARP * (h + 2), compared, lo=0, hi=9)
    for k, name in enumerate(("cropped", "columns", "seams")):
        side.add(k * (narrow + 1) + (narrow - 1) / 2.0, -1.0, name, "diamond")
    t.note(f"Left to right: cropped, {seams} cheapest columns dropped, {seams} seams carved")
