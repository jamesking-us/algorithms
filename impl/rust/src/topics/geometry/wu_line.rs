//! Xiaolin Wu's line: an anti-aliased line that lights two pixels in every column, in proportion.
//!
//! Step one pixel at a time along the axis the line covers more of, as Bresenham does. In each
//! column the true line passes between two pixels; light both, each with the share of the line
//! that is nearer to it. The fractional part of the line's height decides the split.

use std::mem::swap;

use algoviz::prelude::*;

/// Add `coverage` of ink to pixel (x, y). y grows upward, so row 0 is the top. Ink already there
/// (from another line) is kept: the new ink covers the share of the pixel that is still blank, so a
/// pixel never gets brighter than 1.
fn plot(wu: &mut TracedGrid, x: i64, y: i64, coverage: f64) {
    let r = wu.rows() as i64 - 1 - y;
    if coverage <= 0.0 || r < 0 || r >= wu.rows() as i64 || x < 0 || x >= wu.cols() as i64 {
        return;
    }
    let old = wu.get_real(r, x);
    let brightness = old + coverage - old * coverage;
    wu.set_real(r, x, brightness);
    wu.mark(r, x, if brightness >= 0.5 { "done" } else { "visited" });
}

/// Draw the line from (x0, y0) to (x1, y1) into `wu`, and the one-pixel-per-column line into `jagged`.
fn wu_line(wu: &mut TracedGrid, jagged: &mut TracedGrid, t: &Tracer, [mut x0, mut y0, mut x1, mut y1]: [i64; 4]) {
    // Walk along the longer axis, left to right. A steep line is drawn with x and y swapped.
    let steep = (y1 - y0).abs() > (x1 - x0).abs();
    if steep {
        swap(&mut x0, &mut y0);
        swap(&mut x1, &mut y1);
    }
    if x0 > x1 {
        swap(&mut x0, &mut x1);
        swap(&mut y0, &mut y1);
    }
    let dx = x1 - x0;
    let dy = y1 - y0;
    t.set("gradient", if dx != 0 { dy as f64 / dx as f64 } else { 0.0 });

    for x in x0..=x1 {
        // Where the true line crosses this column. The product is a whole number, so the end lands exactly.
        let y = if dx != 0 { y0 as f64 + (dy * (x - x0)) as f64 / dx as f64 } else { y0 as f64 };
        let below = y.floor() as i64;
        let fraction = y - below as f64;
        t.set("y", y);
        // The pixel below gets the share the line is far from the one above, and vice versa.
        plot(wu, if steep { below } else { x }, if steep { x } else { below }, 1.0 - fraction);
        plot(wu, if steep { below + 1 } else { x }, if steep { x } else { below + 1 }, fraction);
        // Bresenham lights only the nearer of the two pixels, at full brightness.
        let nearest = if fraction > 0.5 { below + 1 } else { below };
        let a = if steep { nearest } else { x };
        let b = if steep { x } else { nearest };
        let r = jagged.rows() as i64 - 1 - b;
        jagged.set(r, a, 1);
        jagged.mark(r, a, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Half covered or more");
    t.legend("visited", "Less than half covered");
    let width = input["width"].as_usize();
    let height = input["height"].as_usize();
    let rows: Vec<String> = (0..height).rev().map(|y| y.to_string()).collect();
    let cols: Vec<String> = (0..width).map(|x| x.to_string()).collect();
    let mut wu = t.table("anti-aliased", &rows, &cols);
    let mut jagged = t.table("one pixel per column", &rows, &cols);
    for line in input["lines"].as_array() {
        let x0 = line[0].as_i64();
        let y0 = line[1].as_i64();
        let x1 = line[2].as_i64();
        let y1 = line[3].as_i64();
        t.note(format!("Draw a line from ({x0}, {y0}) to ({x1}, {y1})"));
        wu_line(&mut wu, &mut jagged, t, [x0, y0, x1, y1]);
    }
}
