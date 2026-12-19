//! Catmull-Rom spline: a smooth curve through every control point, built one segment at a time.
//!
//! The segment from P[i] to P[i+1] is a cubic that leaves P[i] along a tangent taken from its
//! neighbours P[i-1] and P[i+1], and arrives at P[i+1] along a tangent taken from P[i] and P[i+2].
//! How far apart the points are counted to be (the knot spacing, |P[i+1] - P[i]| to the power
//! alpha) decides how much the curve overshoots: alpha 0 is uniform, 1/2 centripetal, 1 chordal.

use algoviz::prelude::*;

/// The colour of the curve drawn for each alpha in turn.
const STATES: [&str; 3] = ["done", "path", "target"];

type Positions = Vec<(f64, f64)>;

/// The usual names of the three common choices of alpha.
fn name(alpha: f64) -> &'static str {
    if alpha == 0.0 {
        return "uniform";
    }
    if alpha == 0.5 {
        return "centripetal";
    }
    if alpha == 1.0 {
        return "chordal";
    }
    "other"
}

/// |b - a| to the power alpha, as exp(alpha * log(|b - a|^2) / 2). Equal points count as 1 apart.
fn knot_gap(ax: f64, ay: f64, bx: f64, by: f64, alpha: f64) -> f64 {
    let dx = bx - ax;
    let dy = by - ay;
    let d2 = dx * dx + dy * dy;
    if d2 == 0.0 {
        return 1.0;
    }
    fmath::exp(alpha * fmath::log(d2) / 2.0)
}

/// The tangent at point i, scaled to a segment whose knot gap is `span`. It blends the chord into i
/// and the chord out of i, each divided by its knot gap. With equal gaps it is (P[i+1] - P[i-1]) / 2.
fn tangent(xs: &[f64], ys: &[f64], gaps: &[f64], k: usize, span: f64) -> (f64, f64) {
    let g0 = gaps[k - 1]; // from i-1 to i
    let g1 = gaps[k]; // from i to i+1
    let tx = (xs[k] - xs[k - 1]) / g0 - (xs[k + 1] - xs[k - 1]) / (g0 + g1) + (xs[k + 1] - xs[k]) / g1;
    let ty = (ys[k] - ys[k - 1]) / g0 - (ys[k + 1] - ys[k - 1]) / (g0 + g1) + (ys[k + 1] - ys[k]) / g1;
    (tx * span, ty * span) // per unit of the segment's own parameter, which runs from 0 to 1
}

/// The cubic that starts at p with slope m and ends at q with slope n, at s between 0 and 1.
fn hermite(p: f64, m: f64, q: f64, n: f64, s: f64) -> f64 {
    let s2 = s * s;
    let s3 = s2 * s;
    (2.0 * s3 - 3.0 * s2 + 1.0) * p + (s3 - 2.0 * s2 + s) * m + (-2.0 * s3 + 3.0 * s2) * q + (s3 - s2) * n
}

/// The control points steering segment `seg`: its two ends and their outer neighbours.
fn neighbourhood(control: &[usize], seg: usize) -> Vec<usize> {
    let n = control.len();
    let mut points = Vec::new();
    for k in seg.saturating_sub(1)..(seg + 3).min(n) {
        points.push(control[k]);
    }
    points
}

/// Draw the spline through the control points, `steps` pieces per segment. Returns the points drawn.
fn catmull_rom(
    plane: &mut TracedPlane,
    t: &Tracer,
    control: &[usize],
    alpha: f64,
    steps: i64,
    curve: &str,
    state: &str,
) -> Positions {
    let n = control.len();
    // One extra point at each end, the mirror image of the second point, so every segment has four.
    let mut xs = vec![2.0 * plane.x(control[0]) - plane.x(control[1])];
    let mut ys = vec![2.0 * plane.y(control[0]) - plane.y(control[1])];
    for &p in control {
        xs.push(plane.x(p));
        ys.push(plane.y(p));
    }
    xs.push(2.0 * plane.x(control[n - 1]) - plane.x(control[n - 2]));
    ys.push(2.0 * plane.y(control[n - 1]) - plane.y(control[n - 2]));
    let mut gaps = Vec::new();
    for k in 0..xs.len() - 1 {
        gaps.push(knot_gap(xs[k], ys[k], xs[k + 1], ys[k + 1], alpha));
    }

    let mut drawn: Positions = vec![(xs[1], ys[1])];
    plane.path(curve, &drawn, false, state);
    for seg in 0..n - 1 {
        let a = seg + 1; // the segment runs from xs[a] to xs[a + 1]
        t.set("segment", format!("P{} to P{}", seg, seg + 1));
        plane.mark_all(&neighbourhood(control, seg), "frontier");
        plane.mark_all(&[control[a - 1], control[a]], "active");
        let (mx, my) = tangent(&xs, &ys, &gaps, seg + 1, gaps[a]);
        let (nx, ny) = tangent(&xs, &ys, &gaps, seg + 2, gaps[a]);
        // A third of each tangent, drawn from its end of the segment: the handles of the same curve as a Bezier.
        plane.path("tangents", &[(xs[a] + mx / 3.0, ys[a] + my / 3.0), (xs[a], ys[a])], false, "pivot");
        plane.path(
            "arriving tangent",
            &[(xs[a + 1], ys[a + 1]), (xs[a + 1] - nx / 3.0, ys[a + 1] - ny / 3.0)],
            false,
            "pivot",
        );
        for k in 1..=steps {
            let s = k as f64 / steps as f64;
            let x = hermite(xs[a], mx, xs[a + 1], nx, s);
            let y = hermite(ys[a], my, ys[a + 1], ny, s);
            drawn.push((x, y));
            plane.extend(curve, x, y);
        }
        plane.mark_all(&neighbourhood(control, seg), "idle");
    }
    plane.path("tangents", &[], false, None);
    plane.path("arriving tangent", &[], false, None);
    drawn
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("tree", "Control polygon");
    t.legend("active", "Ends of the segment");
    t.legend("frontier", "Neighbours that set the tangents");
    t.legend("pivot", "Tangent handles");
    let mut plane = t.plane("plane", &input["plane"]);
    let mut control: Vec<usize> = Vec::new();
    for point in input["points"].as_array() {
        let label = format!("P{}", control.len());
        control.push(plane.add_with(point[0].as_f64(), point[1].as_f64(), label.as_str(), "dot"));
    }
    let mut polygon: Positions = Vec::new();
    for &p in &control {
        polygon.push((plane.x(p), plane.y(p)));
    }
    plane.path("control polygon", &polygon, false, "tree");
    let alphas = input["alphas"].as_array();
    for (k, alpha) in alphas.iter().enumerate() {
        let alpha = alpha.as_f64();
        let state = STATES[k % 3];
        t.legend(state, &format!("Curve, {}", name(alpha)));
        t.set("alpha", alpha);
        t.note(format!("The {} spline", name(alpha)));
        catmull_rom(&mut plane, t, &control, alpha, input["steps"].as_i64(), &format!("{} curve", name(alpha)), state);
    }
}
