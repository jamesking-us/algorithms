//! Recursive fractals: shapes drawn by replacing each piece with smaller copies of the whole, down to a set depth.
//!
//! The Koch curve replaces a segment with four segments a third as long, the middle two bent out at
//! 60 degrees. The Sierpinski triangle replaces a triangle with the three corner triangles of half the
//! size. The H-tree draws an H and then a half-size H on each of its four tips.

use algoviz::prelude::*;

type Point = (f64, f64);

const THIRD_TURN: f64 = fmath::PI / 3.0; // 60 degrees

/// Draws one fractal on a plane; `t.enter` shows the depth of each call.
struct Fractals<'a> {
    plane: &'a TracedPlane,
    t: &'a Tracer,
    pieces: i64, // the smallest pieces drawn so far
}

impl Fractals<'_> {
    /// Draw a Koch curve from (x, y) heading at `angle`; return where it ends.
    fn koch(&mut self, x: f64, y: f64, angle: f64, length: f64, depth: i64) -> Point {
        self.t.enter("koch", &[("depth", depth.into())]);
        if depth == 0 {
            // A plain segment: walk `length` in the direction of `angle`.
            let end_x = x + length * fmath::cos(angle);
            let end_y = y + length * fmath::sin(angle);
            self.plane.extend("curve", end_x, end_y);
            self.pieces += 1;
            self.t.set("segments", self.pieces);
            self.t.exit();
            return (end_x, end_y);
        }
        let part = length / 3.0;
        // Straight, turn left 60, turn right 120, turn left 60: four copies a third the size.
        let mut at = self.koch(x, y, angle, part, depth - 1);
        at = self.koch(at.0, at.1, angle + THIRD_TURN, part, depth - 1);
        at = self.koch(at.0, at.1, angle - THIRD_TURN, part, depth - 1);
        at = self.koch(at.0, at.1, angle, part, depth - 1);
        self.t.exit();
        at
    }

    /// Draw the Sierpinski triangle inside the triangle with these three corners.
    fn sierpinski(&mut self, corners: &[Point; 3], depth: i64) {
        self.t.enter("sierpinski", &[("depth", depth.into())]);
        if depth == 0 {
            self.pieces += 1;
            self.plane.path(&format!("triangle {}", self.pieces), corners, true, "path");
            self.t.set("triangles", self.pieces);
            self.t.exit();
            return;
        }
        self.plane.path("splitting", corners, true, "active");
        let (ax, ay) = corners[0];
        let (bx, by) = corners[1];
        let (cx, cy) = corners[2];
        let ab = ((ax + bx) / 2.0, (ay + by) / 2.0);
        let bc = ((bx + cx) / 2.0, (by + cy) / 2.0);
        let ca = ((cx + ax) / 2.0, (cy + ay) / 2.0);
        // Keep the three corner triangles; the middle one, upside down, is left empty.
        self.sierpinski(&[(ax, ay), ab, ca], depth - 1);
        self.sierpinski(&[ab, (bx, by), bc], depth - 1);
        self.sierpinski(&[ca, bc, (cx, cy)], depth - 1);
        self.t.exit();
    }

    /// Draw an H centred on (x, y), `size` wide and tall, then a smaller H-tree on each of its four tips.
    fn h_tree(&mut self, x: f64, y: f64, size: f64, depth: i64) {
        self.t.enter("h_tree", &[("depth", depth.into())]);
        let half = size / 2.0;
        let west = x - half;
        let east = x + half;
        let north = y + half;
        let south = y - half;
        self.pieces += 1;
        // One stroke: down the left bar, across the middle, up the right bar.
        self.plane.path(
            &format!("H {}", self.pieces),
            &[(west, north), (west, south), (west, y), (east, y), (east, north), (east, south)],
            false,
            if depth == 0 { "path" } else { "tree" },
        );
        self.t.set("H shapes", self.pieces);
        if depth > 0 {
            for (tip_x, tip_y) in [(west, north), (west, south), (east, north), (east, south)] {
                self.h_tree(tip_x, tip_y, half, depth - 1);
            }
        }
        self.t.exit();
    }
}

/// Draw the named fractal at this depth, centred on the plane, and return how many smallest pieces it has.
fn draw_fractal(plane: &TracedPlane, t: &Tracer, shape: &str, depth: i64) -> i64 {
    let mut fractals = Fractals { plane, t, pieces: 0 };
    let width = plane.x_max() - plane.x_min();
    let middle_x = plane.x_min() + width / 2.0;
    let middle_y = plane.y_min() + (plane.y_max() - plane.y_min()) / 2.0;
    let rise = fmath::sin(THIRD_TURN); // the height of an equilateral triangle with sides of 1
    if shape == "koch" {
        let size = width * 8.0 / 10.0;
        let x = middle_x - size / 2.0;
        let y = middle_y - size * rise / 6.0; // the bump in the middle stands size * rise / 3 high
        plane.extend("curve", x, y);
        fractals.koch(x, y, 0.0, size, depth);
    } else if shape == "snowflake" {
        // Three Koch curves round a triangle that points down, taken clockwise so that every bump points out.
        let size = width * 7.0 / 10.0;
        let x = middle_x - size / 2.0;
        let y = middle_y + size * rise / 3.0;
        plane.extend("curve", x, y);
        let mut at = fractals.koch(x, y, 0.0, size, depth);
        at = fractals.koch(at.0, at.1, -2.0 * THIRD_TURN, size, depth);
        fractals.koch(at.0, at.1, 2.0 * THIRD_TURN, size, depth);
    } else if shape == "sierpinski" {
        let size = width * 8.0 / 10.0;
        let left = middle_x - size / 2.0;
        let bottom = middle_y - size * rise / 2.0;
        fractals.sierpinski(&[(left, bottom), (left + size, bottom), (middle_x, bottom + size * rise)], depth);
        plane.path("splitting", &[], false, None);
    } else {
        fractals.h_tree(middle_x, middle_y, width * 45.0 / 100.0, depth);
    }
    fractals.pieces
}

pub fn run(input: &Json, t: &Tracer) {
    let plane = t.plane("plane", &input["plane"]);
    draw_fractal(&plane, t, input["shape"].as_str(), input["depth"].as_i64());
}
