//! Convolution: slide a small grid of weights over an image and, at every stop, add up weight times pixel.

use algoviz::prelude::*;

/// Whether the window whose top left corner is (top, left) covers cell (r, c).
fn covers(top: i64, left: i64, size: i64, r: i64, c: i64) -> bool {
    top <= r && r < top + size && left <= c && c < left + size
}

fn on_image(image: &TracedGrid, r: i64, c: i64) -> bool {
    0 <= r && r < image.rows() as i64 && 0 <= c && c < image.cols() as i64
}

/// Show where the window is now: clear the cells it has left and mark the cells it has reached.
fn move_window(image: &TracedGrid, size: i64, old_top: i64, old_left: i64, top: i64, left: i64) {
    for r in old_top..old_top + size {
        for c in old_left..old_left + size {
            if on_image(image, r, c) && !covers(top, left, size, r, c) {
                image.mark(r, c, "idle");
            }
        }
    }
    for r in top..top + size {
        for c in left..left + size {
            if on_image(image, r, c) && !covers(old_top, old_left, size, r, c) {
                image.mark(r, c, "active");
            }
        }
    }
}

/// The sum of kernel weight times image value over the window at (top, left). Outside the image counts as zero.
fn weighted_sum(image: &TracedGrid, kernel: &TracedGrid, t: &Tracer, top: i64, left: i64) -> i64 {
    let mut total = 0;
    for u in 0..kernel.rows() as i64 {
        for v in 0..kernel.cols() as i64 {
            let r = top + u;
            let c = left + v;
            if on_image(image, r, c) {
                let pixel = image.get(r, c);
                let weight = kernel.get(u, v);
                total += pixel * weight;
                t.set("sum", total);
            }
        }
    }
    total
}

/// Fill `output`: cell (i, j) is the weighted sum for the window `stride` times (i, j) cells from the corner.
///
/// `padding` is how far the first window hangs over the top and left edges. The first `shown`
/// windows are recorded product by product; after that only each window's sum is.
fn convolve(
    image: &TracedGrid,
    kernel: &TracedGrid,
    output: &mut TracedGrid,
    t: &Tracer,
    stride: i64,
    padding: i64,
    shown: i64,
) {
    let size = kernel.rows() as i64;
    let mut old_top = -padding - size; // before its first stop the window is off the image, above it
    let mut old_left = -padding;
    for i in 0..output.rows() as i64 {
        for j in 0..output.cols() as i64 {
            let top = i * stride - padding;
            let left = j * stride - padding;
            move_window(image, size, old_top, old_left, top, left);
            old_top = top;
            old_left = left;
            let window = i * output.cols() as i64 + j;
            if window == shown {
                t.note("The remaining windows work the same way: only their sums are shown");
            }
            if window >= shown {
                t.pause();
            }
            let total = weighted_sum(image, kernel, t, top, left);
            if window >= shown {
                t.resume();
                t.set("sum", total);
            }
            output.set(i, j, total);
        }
    }
    move_window(image, size, old_top, old_left, image.rows() as i64, old_left);
}

fn numbers(count: i64) -> Vec<String> {
    (0..count).map(|k| k.to_string()).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    let image = t.grid("image", &input["image"]);
    let kernel = t.grid("kernel", &input["kernel"]);
    let stride = input["stride"].as_i64();
    let padding = input["padding"].as_i64();
    let rows = (image.rows() as i64 + 2 * padding - kernel.rows() as i64) / stride + 1;
    let cols = (image.cols() as i64 + 2 * padding - kernel.cols() as i64) / stride + 1;
    let mut output = t.table("output", &numbers(rows), &numbers(cols));
    t.set("stride", stride);
    t.set("padding", padding);
    convolve(&image, &kernel, &mut output, t, stride, padding, input["shown"].as_i64());
}
