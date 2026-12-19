//! Midpoint circle: the pixels of a circle from one eighth of it, with integer arithmetic only.
//!
//! Start at the rightmost point and climb, one row per step, until the circle turns 45 degrees.
//! In that eighth the circle moves left at most one column per row, so each step asks one
//! question: is the point halfway between the two candidate columns inside the circle? An integer
//! decision variable answers it, updated by additions alone. The circle's symmetry gives the other
//! seven eighths for free.

use algoviz::prelude::*;

/// Light pixel (x, y) if it is on the screen. y grows upward, so row 0 is the top.
fn light(pixels: &TracedGrid, x: i64, y: i64, state: &str) {
    if x >= 0 && x < pixels.cols() as i64 && y >= 0 && y < pixels.rows() as i64 {
        pixels.mark(pixels.rows() as i64 - 1 - y, x, state);
    }
}

/// Light the circle of the given radius around (cx, cy). Returns the offsets computed in the first eighth.
fn midpoint_circle(pixels: &mut TracedGrid, t: &Tracer, cx: i64, cy: i64, radius: i64) -> Vec<(i64, i64)> {
    let mut x = radius;
    let mut y = 0;
    // d = x(x - 1) + (y + 1)^2 - r^2, kept up to date by additions. It is negative exactly when the
    // point halfway between columns x - 1 and x, one row up, is inside the circle.
    let mut d = 1 - radius;
    let mut eighth = Vec::new();
    while x >= y {
        t.set("d", d);
        // The seven mirror images: swap x and y, change their signs.
        let mirrors = [(y, x), (-y, x), (-x, y), (-x, -y), (-y, -x), (y, -x), (x, -y)];
        for (mx, my) in mirrors {
            light(pixels, cx + mx, cy + my, "done");
        }
        // The pixel the arithmetic chose, last, so that its colour wins where mirror images coincide.
        if cx + x >= 0 && cx + x < pixels.cols() as i64 && cy + y >= 0 && cy + y < pixels.rows() as i64 {
            pixels.set(pixels.rows() as i64 - 1 - (cy + y), cx + x, d);
        }
        light(pixels, cx + x, cy + y, "path");
        eighth.push((x, y));
        y += 1;
        if d < 0 {
            // the midpoint is inside the circle: stay in this column
            d += 2 * y + 1;
        } else {
            // the midpoint is outside: move one column in
            x -= 1;
            d += 2 * (y - x) + 1;
        }
    }
    eighth
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Computed");
    t.legend("done", "Mirrored");
    let size = input["size"].as_usize();
    let mut rows = Vec::new();
    let mut cols = Vec::new();
    for k in 0..size {
        rows.push((size - 1 - k).to_string());
        cols.push(k.to_string());
    }
    let mut pixels = t.table("pixels", &rows, &cols);
    for circle in input["circles"].as_array() {
        let c = circle.as_i64_vec();
        t.note(format!("Draw a circle of radius {} around ({}, {})", c[2], c[0], c[1]));
        midpoint_circle(&mut pixels, t, c[0], c[1], c[2]);
    }
}
