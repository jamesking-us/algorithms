"""Dithering: show a grey image with black and white pixels only, so that from a distance the greys survive.

Thresholding turns each pixel white if it is at least half grey and black if not, which wipes out every
shade in between and draws bands. Ordered dithering compares each pixel with its own threshold from a
repeating 4x4 Bayer matrix, so a grey becomes a fixed pattern with the right share of white. Floyd-Steinberg
error diffusion goes through the pixels in reading order, rounds each one to black or white, and hands the
rounding error on to the four neighbours not yet visited: 7/16 to the right, 3/16 below left, 5/16 below and
1/16 below right. What one pixel gets wrong, the next ones make up for.
"""

from collections.abc import Callable

from algoviz import TracedGrid, TracedPlane, Tracer

BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))
SHARES = ((0, 1, 7), (1, -1, 3), (1, 0, 5), (1, 1, 1))  # (down, right, sixteenths) for each neighbour
DETAILED_ROWS = 2  # rows shown pixel by pixel; the rest are shown a row at a time
GAP = -0.5  # the shade of the border between the four pictures
SHARP = 3  # field samples along each side of a pixel, so that pixels show as blocks


def threshold(grey: list[list[float]]) -> list[list[float]]:
    """White where the grey is at least one half, black elsewhere."""
    return [[1.0 if v >= 0.5 else 0.0 for v in row] for row in grey]


def ordered(grey: list[list[float]]) -> list[list[float]]:
    """White where the grey is above the pixel's own threshold from the tiled Bayer matrix."""
    return [[1.0 if v > (BAYER[r % 4][c % 4] + 0.5) / 16.0 else 0.0 for c, v in enumerate(row)]
            for r, row in enumerate(grey)]


def diffuse(buffer: TracedGrid, t: Tracer, h: int, w: int, shown: list[list[float]],
            update: Callable[[], None]) -> list[list[float]]:
    """Floyd-Steinberg error diffusion in place on the buffer, which starts as the grey image."""
    work = [[buffer.real_value(r, c) for c in range(w)] for r in range(h)]
    out = [[0.0] * w for _ in range(h)]
    for r in range(h):
        detailed = r < DETAILED_ROWS
        if r == DETAILED_ROWS:
            t.note("The other rows go the same way; each is shown when it is done")
        if not detailed:
            t.pause()
        for c in range(w):
            old = work[r][c]
            new = 1.0 if old >= 0.5 else 0.0
            error = old - new
            out[r][c] = new
            buffer.set_real(r, c, new)
            buffer.mark(r, c, "visited" if new == 1.0 else "done")
            for down, right, share in SHARES:
                nr, nc = r + down, c + right
                if nr < h and 0 <= nc < w:
                    work[nr][nc] += error * share / 16.0
                    buffer.set_real(nr, nc, work[nr][nc])
        if not detailed:
            t.resume()
            for c in range(w):
                buffer.set_real(r, c, out[r][c])
                buffer.mark(r, c, "visited" if out[r][c] == 1.0 else "done")
        for c in range(w):
            shown[r][c] = out[r][c]
        update()
    return out


def white_share(picture: list[list[float]]) -> int:
    """The share of white pixels, in percent, rounded down."""
    white = 0
    for row in picture:
        for v in row:
            if v == 1.0:
                white += 1
    return white * 100 // (len(picture) * len(picture[0]))


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "White")
    t.legend("done", "Black")
    levels = input["levels"]
    grey = [[x / levels for x in row] for row in input["image"]]
    h, w = len(grey), len(grey[0])
    # Four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
    # between them and a row above each pair for its name.
    quadrants: list[list[list[float]]] = [grey, [[GAP] * w for _ in range(h)], [[GAP] * w for _ in range(h)],
                                          [[GAP] * w for _ in range(h)]]
    mosaic = t.plane("pictures", {"x_min": -0.5, "x_max": 2 * w + 0.5, "y_min": -0.5, "y_max": 2 * h + 1.5})

    def shade(x: float, y: float) -> float:
        c, row = min(2 * w, int(x + 0.5)), min(2 * h + 1, int(y + 0.5))
        if c == w or row == h or row == 2 * h + 1:
            return GAP
        picture = quadrants[(0 if row > h else 2) + (1 if c > w else 0)]
        value = picture[(2 * h - row) if row > h else (h - 1 - row)][c - w - 1 if c > w else c]
        return int(value * 100.0 + 0.5) / 100.0 if value > 0.0 else value  # to two places, for display

    def update() -> None:
        mosaic.set_field(SHARP * (2 * w + 1), SHARP * (2 * h + 2), shade, lo=GAP, hi=1.0)

    for k, name in enumerate(("grey", "threshold", "Bayer 4x4", "error diffusion")):
        mosaic.add((w + 1) * (k % 2) + (w - 1) / 2.0, 2 * h + 1 if k < 2 else h, name, "diamond")
    update()
    t.set("grey", white_share_of_grey(grey))

    quadrants[1] = threshold(grey)
    update()
    t.set("threshold", white_share(quadrants[1]))
    t.note("Threshold at one half: every shade becomes black or white, and the steps between them are lost")

    quadrants[2] = ordered(grey)
    update()
    t.set("Bayer", white_share(quadrants[2]))
    t.note("Ordered dithering: each pixel has its own threshold from the 4x4 Bayer matrix")

    t.note("Error diffusion: round each pixel and pass the error on, 7/16 right, 3/16, 5/16 and 1/16 below")
    buffer = t.grid("buffer", {"values": grey, "row_labels": [str(r) for r in range(h)],
                               "col_labels": [str(c) for c in range(w)]})
    out = diffuse(buffer, t, h, w, quadrants[3], update)
    t.set("diffusion", white_share(out))


def white_share_of_grey(grey: list[list[float]]) -> int:
    """The average grey, in percent of white, rounded down."""
    total = 0.0
    for row in grey:
        for v in row:
            total += v
    return int(total * 100.0 / (len(grey) * len(grey[0])))
