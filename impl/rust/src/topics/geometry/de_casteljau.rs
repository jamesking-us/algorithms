//! De Casteljau's algorithm: a point of a Bezier curve by repeated linear interpolation.
//!
//! For a parameter t between 0 and 1, replace each pair of neighbouring control points by the
//! point a fraction t of the way from the first to the second. That leaves one point fewer. Do it
//! again with the new points, and again, until one point is left: it is the curve's point at t.

use algoviz::prelude::*;

/// The colour of each level of the construction.
const LEVELS: [&str; 5] = ["frontier", "active", "pivot", "visited", "target"];
/// The name of each level's points: Q0, Q1, ... then R0, R1, ...; the last point is B.
const LETTERS: &[u8] = b"QRSTUVWXYZ";

type Positions = Vec<(f64, f64)>;

/// The number a fraction t of the way from a to b.
fn lerp(a: f64, b: f64, t: f64) -> f64 {
    (1.0 - t) * a + t * b
}

/// The curve's point at t, drawing the construction: each level of interpolated points and the lines through them.
fn de_casteljau(plane: &mut TracedPlane, t_value: f64, control: &[usize]) -> (f64, f64) {
    let mut level = control.to_vec();
    let mut made = Vec::new();
    let mut depth = 0;
    while level.len() > 1 {
        depth += 1;
        let mut below = Vec::new();
        for i in 0..level.len() - 1 {
            plane.pair(level[i], level[i + 1]);
            let x = lerp(plane.x(level[i]), plane.x(level[i + 1]), t_value);
            let y = lerp(plane.y(level[i]), plane.y(level[i + 1]), t_value);
            if level.len() == 2 {
                below.push(plane.add_with(x, y, "B", "diamond"));
            } else {
                let letter = LETTERS[(depth - 1) % LETTERS.len()] as char;
                below.push(plane.add_with(x, y, format!("{letter}{i}").as_str(), "dot"));
            }
        }
        made.extend_from_slice(&below);
        if below.len() > 1 {
            let state = LEVELS[(depth - 1) % 5];
            plane.mark_all(&below, state);
            let line: Positions = below.iter().map(|&p| (plane.x(p), plane.y(p))).collect();
            plane.path(&format!("level {depth}"), &line, false, state);
        }
        level = below;
    }
    let point = level[0];
    plane.mark(point, "path");
    let x = plane.x(point);
    let y = plane.y(point);
    // Clear the construction away before the next t.
    plane.remove_all(&made);
    for d in 1..depth {
        plane.path(&format!("level {d}"), &[], false, None);
    }
    (x, y)
}

/// The curve at t = 0, 1/steps, 2/steps, ..., 1.
fn trace_curve(plane: &mut TracedPlane, t: &Tracer, control: &[usize], steps: i64) -> Positions {
    let mut curve = Positions::new();
    for k in 0..=steps {
        let t_value = k as f64 / steps as f64;
        t.set("t", t_value);
        let (x, y) = de_casteljau(plane, t_value, control);
        curve.push((x, y));
        if k == 0 {
            plane.path("curve", &curve, false, "done");
        } else {
            plane.extend("curve", x, y);
        }
    }
    curve
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("tree", "Control polygon");
    t.legend("frontier", "Level 1");
    t.legend("active", "Level 2");
    t.legend("pivot", "Level 3");
    t.legend("visited", "Level 4");
    t.legend("path", "Point on the curve");
    t.legend("done", "Curve");
    let mut plane = t.plane("plane", &input["plane"]);
    let mut control = Vec::new();
    let mut polygon = Positions::new();
    for point in input["points"].as_array() {
        let label = format!("P{}", control.len());
        let p = plane.add_with(point[0].as_f64(), point[1].as_f64(), label.as_str(), "dot");
        control.push(p);
        polygon.push((plane.x(p), plane.y(p)));
    }
    plane.path("control polygon", &polygon, false, "tree");
    trace_curve(&mut plane, t, &control, input["steps"].as_i64());
}
