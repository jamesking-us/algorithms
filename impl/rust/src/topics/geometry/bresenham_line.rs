//! Bresenham's line: the pixels nearest a straight line, found with integer additions only.
//!
//! Step one pixel at a time along the axis the line covers more of. An integer error term tracks
//! how far the true line has drifted from the pixel being drawn; once the drift passes half a
//! pixel, take one step along the other axis too. Everything is doubled so the half is an integer.

use algoviz::prelude::*;

type Lit = Vec<Vec<bool>>;

/// Light pixel (x, y) and write the error term into it. y grows upward, so row 0 is the top.
fn light(pixels: &mut TracedGrid, lit: &mut Lit, x: i64, y: i64, error: i64) {
    let r = pixels.rows() as i64 - 1 - y;
    pixels.set(r, x, error);
    pixels.mark(r, x, if lit[y as usize][x as usize] { "path" } else { "done" });
    lit[y as usize][x as usize] = true;
}

/// Light the pixels of the line from (x0, y0) to (x1, y1), in any of the eight octants. Returns them in order.
fn bresenham(
    pixels: &mut TracedGrid,
    t: &Tracer,
    lit: &mut Lit,
    (x0, y0): (i64, i64),
    (x1, y1): (i64, i64),
) -> Vec<(i64, i64)> {
    let dx = (x1 - x0).abs();
    let dy = (y1 - y0).abs();
    let sx = if x1 >= x0 { 1 } else { -1 };
    let sy = if y1 >= y0 { 1 } else { -1 };
    // The octant comes down to three choices: which axis is longer, and which way each one runs.
    let steep = dy > dx;
    let major = if steep { dy } else { dx };
    let minor = if steep { dx } else { dy };
    t.set("major axis", if steep { "y" } else { "x" });
    t.set("step", format!("({sx}, {sy})"));
    let mut error = 2 * minor - major; // twice the drift past the half-pixel mark, measured in units of 1 / major
    let mut x = x0;
    let mut y = y0;
    let mut line = Vec::new();
    for _ in 0..=major {
        t.set("error", error);
        light(pixels, lit, x, y, error);
        line.push((x, y));
        if error > 0 {
            // the line has drifted more than half a pixel: step along the minor axis as well
            if steep {
                x += sx;
            } else {
                y += sy;
            }
            error -= 2 * major;
        }
        error += 2 * minor;
        if steep {
            y += sy;
        } else {
            x += sx;
        }
    }
    line
}

/// Labels for the rows (y, top first) or columns (x) of the screen.
fn numbers(count: usize, descending: bool) -> Vec<String> {
    (0..count).map(|k| (if descending { count - 1 - k } else { k }).to_string()).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Lit");
    t.legend("path", "Lit again");
    t.legend("target", "End point");
    let width = input["width"].as_usize();
    let height = input["height"].as_usize();
    let mut pixels = t.table("pixels", &numbers(height, true), &numbers(width, false));
    let mut lit = vec![vec![false; width]; height];
    for line in input["lines"].as_array() {
        let ends = line.as_i64_vec();
        t.note(format!("Draw a line from ({}, {}) to ({}, {})", ends[0], ends[1], ends[2], ends[3]));
        pixels.mark(height as i64 - 1 - ends[3], ends[2], "target");
        bresenham(&mut pixels, t, &mut lit, (ends[0], ends[1]), (ends[2], ends[3]));
    }
}
