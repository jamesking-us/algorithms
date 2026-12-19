//! Power iteration: multiply a vector by a matrix again and again, rescaling it to length 1, and it turns towards
//! the direction the matrix stretches most: the eigenvector of the eigenvalue largest in size.
//!
//! Write the start as a mix of eigenvectors. Each multiplication scales every part by its eigenvalue, so
//! after k steps the part along the dominant eigenvector has grown by its eigenvalue to the power k, more
//! than any other. The Rayleigh quotient v · Av of the unit vector v then estimates that eigenvalue.

use algoviz::prelude::*;

/// Return the dominant eigenvalue of the 2×2 matrix, or nothing if the vector has not settled after max_steps.
///
/// The vector has settled when a step turns it by less than tolerance (allowing it to flip, which a
/// negative eigenvalue does at every step).
fn power_iteration(
    matrix: &TracedGrid,
    start: (f64, f64),
    tolerance: f64,
    max_steps: i64,
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
) -> Option<f64> {
    let (mut vx, mut vy) = start;
    let a = matrix.get_real(0, 0);
    let b = matrix.get_real(0, 1);
    let c = matrix.get_real(1, 0);
    let d = matrix.get_real(1, 1);
    let mut length = (vx * vx + vy * vy).sqrt();
    vx /= length;
    vy /= length;
    let mut point = plane.add_with(vx, vy, "v0", "dot");
    plane.path("vector v", &[(0.0, 0.0), (vx, vy)], false, "active");
    for step in 1..=max_steps {
        let mut wx = a * vx + b * vy;
        let mut wy = c * vx + d * vy;
        plane.path("image A v", &[(0.0, 0.0), (wx, wy)], false, "frontier");
        let rayleigh = vx * wx + vy * wy; // v · Av, with v of length 1
        chart.add("Rayleigh quotient", step, rayleigh);
        t.set("Rayleigh quotient", rayleigh);
        length = (wx * wx + wy * wy).sqrt();
        if length == 0.0 {
            t.note("A v is zero: v lies along an eigenvector whose eigenvalue is 0, and there is nothing to rescale");
            return None;
        }
        wx /= length;
        wy /= length;
        // How far v turned: the smaller of |w − v|² and |w + v|², so that a flip to −v counts as no turn.
        let minus = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
        let plus = (wx + vx) * (wx + vx) + (wy + vy) * (wy + vy);
        let turned = minus.min(plus);
        vx = wx;
        vy = wy;
        plane.mark(point, "visited");
        point = plane.add_with(vx, vy, format!("v{step}").as_str(), "dot");
        plane.path("vector v", &[(0.0, 0.0), (vx, vy)], false, "active");
        if turned <= tolerance * tolerance {
            plane.path("image A v", &[], false, None);
            plane.mark(point, "path");
            return Some(rayleigh);
        }
    }
    t.note(format!("After {max_steps} steps v is still turning: no single direction has taken over"));
    None
}

/// Points around the circle of radius 1, where every rescaled vector ends.
fn unit_circle(segments: i64) -> Vec<(f64, f64)> {
    let mut circle = Vec::new();
    for k in 0..segments {
        let angle = 2.0 * fmath::PI * k as f64 / segments as f64;
        circle.push((fmath::cos(angle), fmath::sin(angle)));
    }
    circle
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Vector v");
    t.legend("frontier", "Image A v");
    let mut plane = t.plane("vectors", &input["plane"]);
    plane.path("unit circle", &unit_circle(48), true, None);
    let matrix = t.grid(
        "A",
        &Json::object(vec![
            ("values", input["matrix"].clone()),
            ("row_labels", Json::from(["1", "2"])),
            ("col_labels", Json::from(["1", "2"])),
        ]),
    );
    let chart = t.plot("estimates", &["Rayleigh quotient", "dominant eigenvalue"], "step", "estimate");
    let max_steps = input["max_steps"].as_i64();
    if input.contains("eigenvalue") {
        // the answer, when known, drawn as a level line to compare against
        chart.add("dominant eigenvalue", 1, input["eigenvalue"].as_f64());
        chart.add("dominant eigenvalue", max_steps, input["eigenvalue"].as_f64());
    }
    let start = &input["start"];
    power_iteration(
        &matrix,
        (start[0].as_f64(), start[1].as_f64()),
        input["tolerance"].as_f64(),
        max_steps,
        &mut plane,
        &chart,
        t,
    );
}
