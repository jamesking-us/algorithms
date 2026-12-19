//! Cohen-Sutherland line clipping: cut a segment down to the part inside a rectangle.
//!
//! Each end gets a four-bit outcode saying which of the rectangle's four lines it lies beyond.
//! Two zero codes mean the whole segment is inside; a bit the two codes share means both ends are
//! beyond the same line, so the whole segment is outside. Otherwise move one outside end to where
//! the segment crosses one of the lines it is beyond, and look at the codes again.

use algoviz::prelude::*;

const TOP: i64 = 8;
const BOTTOM: i64 = 4;
const RIGHT: i64 = 2;
const LEFT: i64 = 1;
const BITS: [i64; 4] = [TOP, BOTTOM, RIGHT, LEFT];
const EDGES: [&str; 4] = ["top", "bottom", "right", "left"];

struct Window {
    x_min: f64,
    y_min: f64,
    x_max: f64,
    y_max: f64,
}

/// Which of the window's four lines the point (x, y) is beyond. A point on a line is not beyond it.
fn outcode(w: &Window, x: f64, y: f64) -> i64 {
    let mut code = 0;
    if y > w.y_max {
        code |= TOP;
    } else if y < w.y_min {
        code |= BOTTOM;
    }
    if x > w.x_max {
        code |= RIGHT;
    } else if x < w.x_min {
        code |= LEFT;
    }
    code
}

/// Write an outcode into its row of the table, one bit per column.
fn show_code(codes: &mut TracedGrid, row: usize, code: i64) {
    for c in 0..4 {
        codes.set(row, c, if (code & BITS[c]) != 0 { 1 } else { 0 });
    }
}

/// Clip segment k, between points p and q. Returns the part inside the window, or nothing if there is none.
fn clip(
    plane: &mut TracedPlane,
    codes: &mut TracedGrid,
    t: &Tracer,
    w: &Window,
    (p, q): (usize, usize),
    k: i64,
) -> Option<[f64; 4]> {
    let segment = format!("segment {k}");
    let mut x0 = plane.x(p);
    let mut y0 = plane.y(p);
    let mut x1 = plane.x(q);
    let mut y1 = plane.y(q);
    let start_x0 = x0;
    let start_y0 = y0;
    let start_x1 = x1;
    let start_y1 = y1;
    let mut code0 = outcode(w, x0, y0);
    show_code(codes, 0, code0);
    let mut code1 = outcode(w, x1, y1);
    show_code(codes, 1, code1);
    loop {
        if (code0 | code1) == 0 {
            t.note("Both outcodes are 0000: the whole segment is inside. Keep it.");
            plane.path(&segment, &[(x0, y0), (x1, y1)], false, "done");
            plane.mark_all(&[p, q], "done");
            return Some([x0, y0, x1, y1]);
        }
        if (code0 & code1) != 0 {
            t.note("The outcodes share a bit: both ends are beyond the same line. Nothing is inside.");
            plane.path(&segment, &[(x0, y0), (x1, y1)], false, "rejected");
            plane.mark_all(&[p, q], "rejected");
            return None;
        }
        // At least one end is outside, and the segment may still cross the window: move that end
        // to where the segment crosses the first line its code says it is beyond.
        let row = if code0 != 0 { 0 } else { 1 };
        let code = if code0 != 0 { code0 } else { code1 };
        let column;
        let x;
        let y;
        let line;
        if code & TOP != 0 {
            column = 0;
            x = x0 + (x1 - x0) * (w.y_max - y0) / (y1 - y0);
            y = w.y_max;
            line = [(plane.x_min(), w.y_max), (plane.x_max(), w.y_max)];
        } else if code & BOTTOM != 0 {
            column = 1;
            x = x0 + (x1 - x0) * (w.y_min - y0) / (y1 - y0);
            y = w.y_min;
            line = [(plane.x_min(), w.y_min), (plane.x_max(), w.y_min)];
        } else if code & RIGHT != 0 {
            column = 2;
            x = w.x_max;
            y = y0 + (y1 - y0) * (w.x_max - x0) / (x1 - x0);
            line = [(w.x_max, plane.y_min()), (w.x_max, plane.y_max())];
        } else {
            column = 3;
            x = w.x_min;
            y = y0 + (y1 - y0) * (w.x_min - x0) / (x1 - x0);
            line = [(w.x_min, plane.y_min()), (w.x_min, plane.y_max())];
        }
        t.set("clip against", EDGES[column]);
        codes.mark(row, column, "pivot");
        plane.path("clip line", &line, false, "pivot");
        // Everything from the original end to the crossing is outside: grey it out, then move the end.
        if row == 0 {
            plane.path(&format!("piece cut off at P{k}"), &[(start_x0, start_y0), (x, y)], false, "rejected");
            plane.move_to(p, x, y);
            x0 = x;
            y0 = y;
            code0 = outcode(w, x0, y0);
        } else {
            plane.path(&format!("piece cut off at Q{k}"), &[(start_x1, start_y1), (x, y)], false, "rejected");
            plane.move_to(q, x, y);
            x1 = x;
            y1 = y;
            code1 = outcode(w, x1, y1);
        }
        plane.path(&segment, &[(x0, y0), (x1, y1)], false, "active");
        plane.path("clip line", &[], false, None);
        codes.mark(row, column, "idle");
        show_code(codes, row, if row == 0 { code0 } else { code1 });
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Window");
    t.legend("pivot", "Clip line");
    t.legend("active", "Being clipped");
    t.legend("done", "Kept");
    t.legend("rejected", "Cut off");
    let mut plane = t.plane("plane", &input["plane"]);
    let bounds = &input["window"];
    let w = Window {
        x_min: bounds[0].as_f64(),
        y_min: bounds[1].as_f64(),
        x_max: bounds[2].as_f64(),
        y_max: bounds[3].as_f64(),
    };
    plane.path(
        "window",
        &[(w.x_min, w.y_min), (w.x_max, w.y_min), (w.x_max, w.y_max), (w.x_min, w.y_max)],
        true,
        "target",
    );
    let mut codes = t.table("outcodes", &["P", "Q"], &EDGES);
    let mut k = 0;
    for segment in input["segments"].as_array() {
        k += 1;
        let p = plane.add_with(segment[0].as_f64(), segment[1].as_f64(), format!("P{k}").as_str(), "dot");
        let q = plane.add_with(segment[2].as_f64(), segment[3].as_f64(), format!("Q{k}").as_str(), "dot");
        plane.path(&format!("segment {k}"), &[(plane.x(p), plane.y(p)), (plane.x(q), plane.y(q))], false, "active");
        clip(&mut plane, &mut codes, t, &w, (p, q), k);
    }
}
