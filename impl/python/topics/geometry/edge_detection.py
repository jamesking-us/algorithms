"""Edge detection (Canny) and the Hough transform on a small grey image.

Canny: blur the image a little, so that single noisy pixels do not look like edges; measure the gradient
at every pixel with the Sobel filters; keep only pixels whose gradient is at least as strong as both
neighbours across the edge (non-maximum suppression), which thins every edge to one pixel; then call a
pixel strong above the high threshold and weak above the low one, and keep a weak pixel only if a chain of
weak pixels joins it to a strong one (hysteresis). Hough: every edge pixel votes for each line through it,
written as x cos(theta) + y sin(theta) = rho; lines that many pixels lie on collect many votes.
"""

import math
from collections import deque

from algoviz import Prng, TracedPlane, Tracer, fmath

GAUSS = ((1, 2, 1), (2, 4, 2), (1, 2, 1))  # weights out of 16
SOBEL_X = ((-1, 0, 1), (-2, 0, 2), (-1, 0, 1))
SOBEL_Y = ((-1, -2, -1), (0, 0, 0), (1, 2, 1))
TAN_22_5 = 0.41421356237309503  # tan(22.5 degrees): below this slope the gradient counts as horizontal
TAN_67_5 = 2.414213562373095  # tan(67.5 degrees): above this it counts as vertical
ANGLES = 12  # theta = 0, 15, ..., 165 degrees
STEP = 15
SHARP = 3  # field samples along each side of a pixel, so that pixels show as blocks
COS = [fmath.cos(k * fmath.PI / ANGLES) for k in range(ANGLES)]
SIN = [fmath.sin(k * fmath.PI / ANGLES) for k in range(ANGLES)]


def square_root(x: float) -> float:
    """Newton's method from above: each step lands nearer the root, until it stops getting smaller."""
    if x <= 0.0:
        return 0.0
    r = x if x > 1.0 else 1.0
    while True:
        nxt = 0.5 * (r + x / r)
        if nxt >= r:
            return r
        r = nxt


def tenths(value: float) -> float:
    """A value that is never negative, rounded to one decimal place for display."""
    return int(value * 10.0 + 0.5) / 10.0


def filtered(image: list[list[float]], kernel: tuple, scale: float) -> list[list[float]]:
    """The image filtered with a 3x3 kernel, divided by scale. The outermost pixels are copied (blur) or 0."""
    h, w = len(image), len(image[0])
    out = [[image[r][c] if scale > 1.0 else 0.0 for c in range(w)] for r in range(h)]
    for r in range(1, h - 1):
        for c in range(1, w - 1):
            total = 0.0
            for i in range(3):
                for j in range(3):
                    total += kernel[i][j] * image[r - 1 + i][c - 1 + j]
            out[r][c] = total / scale
    return out


def across(gx: float, gy: float) -> tuple[int, int]:
    """The step (dr, dc) to the neighbour across the edge, along the gradient, rounded to one of four directions."""
    ax, ay = abs(gx), abs(gy)
    if ay <= TAN_22_5 * ax:
        return 0, 1  # the gradient runs left to right: the edge is vertical
    if ay >= TAN_67_5 * ax:
        return 1, 0  # the gradient runs up and down: the edge is horizontal
    return (1, 1) if gx * gy > 0.0 else (1, -1)


def thin(magnitude: list[list[float]], gx: list[list[float]], gy: list[list[float]]) -> list[list[float]]:
    """Non-maximum suppression: keep a pixel only where its gradient is at least as strong as both neighbours
    across the edge (strictly stronger than the one before, so that a two-pixel ridge keeps one pixel)."""
    h, w = len(magnitude), len(magnitude[0])
    out = [[0.0] * w for _ in range(h)]
    for r in range(1, h - 1):
        for c in range(1, w - 1):
            dr, dc = across(gx[r][c], gy[r][c])
            m = magnitude[r][c]
            if m > magnitude[r - dr][c - dc] and m >= magnitude[r + dr][c + dc]:
                out[r][c] = m
    return out


def hysteresis(picture: TracedPlane, thinned: list[list[float]], low: float, high: float, t: Tracer) -> list[tuple[int, int]]:
    """Find strong and weak pixels and keep the weak ones joined to a strong one. Returns the edge pixels."""
    h, w = len(thinned), len(thinned[0])
    point = [[-1] * w for _ in range(h)]
    strong, weak = [], []
    for r in range(h):
        for c in range(w):
            if thinned[r][c] >= low:
                point[r][c] = picture.add(c, h - 1 - r)
                (strong if thinned[r][c] >= high else weak).append(point[r][c])
    picture.mark_all(strong, "done")
    picture.mark_all(weak, "frontier")
    t.set("strong", len(strong))
    t.set("weak", len(weak))
    t.note("Keep each weak pixel that a chain of weak pixels joins to a strong one")
    kept = [[thinned[r][c] >= high for c in range(w)] for r in range(h)]
    queue = deque((r, c) for r in range(h) for c in range(w) if kept[r][c])
    while queue:
        r, c = queue.popleft()
        for dr in (-1, 0, 1):
            for dc in (-1, 0, 1):
                nr, nc = r + dr, c + dc
                if 0 <= nr < h and 0 <= nc < w and point[nr][nc] >= 0 and not kept[nr][nc]:
                    kept[nr][nc] = True
                    picture.mark(point[nr][nc], "done")
                    queue.append((nr, nc))
    lonely = [point[r][c] for r in range(h) for c in range(w) if point[r][c] >= 0 and not kept[r][c]]
    if lonely:
        picture.mark_all(lonely, "rejected")
        picture.remove_all(lonely)
    t.set("edge pixels", len(strong) + len(weak) - len(lonely))
    return [(r, c) for r in range(h) for c in range(w) if point[r][c] >= 0 and kept[r][c]]


def reach(h: int, w: int) -> int:
    """The smallest whole number at least as large as the image's diagonal: no rho is larger."""
    d = 0
    while d * d < (w - 1) * (w - 1) + (h - 1) * (h - 1):
        d += 1
    return d


def hough(votes: TracedPlane, edges: list[tuple[int, int]], h: int, w: int, t: Tracer) -> list[list[int]]:
    """Every edge pixel votes once for each angle. Returns the accumulator, indexed [angle][rho + w - 1]."""
    lowest = 1 - w  # x cos(theta) + y sin(theta) is never below -(w - 1), since sin(theta) >= 0
    bins = reach(h, w) - lowest + 1
    acc = [[0] * bins for _ in range(ANGLES)]
    for n, (r, c) in enumerate(edges):
        x, y = c, h - 1 - r
        for k in range(ANGLES):
            rho = x * COS[k] + y * SIN[k]
            acc[k][int(math.floor(rho + 0.5)) - lowest] += 1
        if n + 1 == len(edges) or edges[n + 1][0] != r:  # show the votes after each row of the image
            votes.set_field(ANGLES, bins, lambda a, p: acc[int(a + 0.5) // STEP][int(p - lowest + 0.5)], lo=0, hi=h)
            t.set("votes cast", (n + 1) * ANGLES)
    return acc


def strongest(acc: list[list[int]], count: int, least: int) -> list[tuple[int, int]]:
    """Up to `count` (angle, rho bin) cells with the most votes, at least `least`, none next to one already
    taken (the angle wraps round). Ties go to the smaller angle, then the smaller rho."""
    taken: list[tuple[int, int]] = []
    for _ in range(count):
        pick, most = None, least - 1
        for k in range(ANGLES):
            for b in range(len(acc[k])):
                near = False
                for tk, tb in taken:
                    dk = (k - tk + ANGLES) % ANGLES
                    if (dk <= 1 or dk == ANGLES - 1) and abs(b - tb) <= 1:
                        near = True
                if acc[k][b] > most and not near:
                    pick, most = (k, b), acc[k][b]
        if pick is None:
            break
        taken.append(pick)
    return taken


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Edge")
    t.legend("frontier", "Weak, not yet joined")
    t.legend("rejected", "Weak, alone")
    t.legend("target", "Line found")
    image = [[float(x) for x in row] for row in input["image"]]
    h, w = len(image), len(image[0])
    if input.get("noise", 0) > 0:
        prng = Prng(input["seed"])
        spread = input["noise"]
        for r in range(h):
            for c in range(w):
                shaken = image[r][c] + prng.next_int(2 * spread + 1) - spread
                image[r][c] = float(min(9, max(0, int(shaken))))
    picture = t.plane("picture", {"x_min": -0.5, "x_max": w - 0.5, "y_min": -0.5, "y_max": h - 0.5})
    votes = t.plane("votes", {"x_min": 0, "x_max": (ANGLES - 1) * STEP, "y_min": 1 - w, "y_max": reach(h, w),
                              "x_label": "theta (degrees)", "y_label": "rho"})

    def show(a: list[list[float]], hi: float) -> None:
        """Colour the picture with a, row 0 along the top, each pixel a square block, to one decimal place."""
        picture.set_field(SHARP * w, SHARP * h,
                          lambda x, y: tenths(a[h - 1 - min(h - 1, int(y + 0.5))][min(w - 1, int(x + 0.5))]), lo=0, hi=hi)

    show(image, 9)
    t.note("Blur with weights 1 2 1 / 2 4 2 / 1 2 1, out of 16, so that single noisy pixels count for less")
    blurred = filtered(image, GAUSS, 16.0)
    show(blurred, 9)
    gx = filtered(blurred, SOBEL_X, 1.0)
    gy = filtered(blurred, SOBEL_Y, 1.0)
    magnitude = [[square_root(gx[r][c] * gx[r][c] + gy[r][c] * gy[r][c]) for c in range(w)] for r in range(h)]
    t.note("Sobel: the gradient's strength at each pixel")
    show(magnitude, 36)
    t.note("Keep only pixels at least as strong as both neighbours across the edge")
    thinned = thin(magnitude, gx, gy)
    show(thinned, 36)
    t.set("low", input["low"])
    t.set("high", input["high"])
    edges = hysteresis(picture, thinned, input["low"], input["high"], t)
    show(image, 9)

    t.note("Hough: each edge pixel votes for every line through it, one per angle")
    acc = hough(votes, edges, h, w, t)
    for k, b in strongest(acc, input["lines"], input["votes"]):
        rho = b + 1 - w
        found = votes.add(k * STEP, rho, f"{acc[k][b]} votes", "diamond")
        votes.mark(found, "target")
        if abs(SIN[k]) >= abs(COS[k]):  # closer to horizontal: run across from left to right
            ends = [(-0.5, (rho + 0.5 * COS[k]) / SIN[k]), (w - 0.5, (rho - (w - 0.5) * COS[k]) / SIN[k])]
        else:
            ends = [((rho + 0.5 * SIN[k]) / COS[k], -0.5), ((rho - (h - 0.5) * SIN[k]) / COS[k], h - 0.5)]
        picture.path(f"theta {k * STEP}, rho {rho}", ends, state="target")
