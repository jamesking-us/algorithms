"""Convolution: slide a small grid of weights over an image and, at every stop, add up weight times pixel."""

from algoviz import TracedGrid, Tracer


def covers(top: int, left: int, size: int, r: int, c: int) -> bool:
    """Whether the window whose top left corner is (top, left) covers cell (r, c)."""
    return top <= r < top + size and left <= c < left + size


def on_image(image: TracedGrid, r: int, c: int) -> bool:
    return 0 <= r < image.rows() and 0 <= c < image.cols()


def move_window(image: TracedGrid, size: int, old_top: int, old_left: int, top: int, left: int) -> None:
    """Show where the window is now: clear the cells it has left and mark the cells it has reached."""
    for r in range(old_top, old_top + size):
        for c in range(old_left, old_left + size):
            if on_image(image, r, c) and not covers(top, left, size, r, c):
                image.mark(r, c, "idle")
    for r in range(top, top + size):
        for c in range(left, left + size):
            if on_image(image, r, c) and not covers(old_top, old_left, size, r, c):
                image.mark(r, c, "active")


def weighted_sum(image: TracedGrid, kernel: TracedGrid, t: Tracer, top: int, left: int) -> int:
    """The sum of kernel weight times image value over the window at (top, left). Outside the image counts as zero."""
    total = 0
    for u in range(kernel.rows()):
        for v in range(kernel.cols()):
            r = top + u
            c = left + v
            if on_image(image, r, c):
                pixel = image.get(r, c)
                weight = kernel.get(u, v)
                total += pixel * weight
                t.set("sum", total)
    return total


def convolve(image: TracedGrid, kernel: TracedGrid, output: TracedGrid, t: Tracer, stride: int, padding: int, shown: int) -> None:
    """Fill `output`: cell (i, j) is the weighted sum for the window `stride` times (i, j) cells from the corner.

    `padding` is how far the first window hangs over the top and left edges. The first `shown`
    windows are recorded product by product; after that only each window's sum is.
    """
    size = kernel.rows()
    old_top = -padding - size  # before its first stop the window is off the image, above it
    old_left = -padding
    for i in range(output.rows()):
        for j in range(output.cols()):
            top = i * stride - padding
            left = j * stride - padding
            move_window(image, size, old_top, old_left, top, left)
            old_top = top
            old_left = left
            window = i * output.cols() + j
            if window == shown:
                t.note("The remaining windows work the same way: only their sums are shown")
            if window >= shown:
                t.pause()
            total = weighted_sum(image, kernel, t, top, left)
            if window >= shown:
                t.resume()
                t.set("sum", total)
            output.set(i, j, total)
    move_window(image, size, old_top, old_left, image.rows(), old_left)


def run(input: dict, t: Tracer) -> None:
    image = t.grid("image", input["image"])
    kernel = t.grid("kernel", input["kernel"])
    stride = input["stride"]
    padding = input["padding"]
    rows = (image.rows() + 2 * padding - kernel.rows()) // stride + 1
    cols = (image.cols() + 2 * padding - kernel.cols()) // stride + 1
    output = t.table("output", [str(i) for i in range(rows)], [str(j) for j in range(cols)])
    t.set("stride", stride)
    t.set("padding", padding)
    convolve(image, kernel, output, t, stride, padding, input["shown"])
