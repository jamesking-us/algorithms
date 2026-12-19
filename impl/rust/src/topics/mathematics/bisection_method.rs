//! Bisection method: trap a root between two points where the function has opposite signs, then halve the gap.

use algoviz::prelude::*;

/// The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.
fn value(coefficients: &[f64], x: f64) -> f64 {
    let mut total = 0.0;
    for k in (0..coefficients.len()).rev() {
        total = total * x + coefficients[k];
    }
    total
}

/// Whether two nonzero numbers are both negative or both positive. Comparing signs, unlike p * q > 0, cannot underflow.
fn same_sign(p: f64, q: f64) -> bool {
    (p < 0.0) == (q < 0.0)
}

/// How far to go: stop within `tolerance` of the root, or after `max_steps` halvings.
struct Limits {
    tolerance: f64,
    max_steps: i64,
}

/// Return an x within tolerance of a root in [a, b], or nothing if f(a) and f(b) have the same sign.
fn bisect(
    coefficients: &[f64],
    mut a: f64,
    mut b: f64,
    limits: &Limits,
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
) -> Option<f64> {
    let mut fa = value(coefficients, a);
    let mut fb = value(coefficients, b);
    let left = plane.add_with(a, fa, "a", "dot");
    let right = plane.add_with(b, fb, "b", "dot");
    plane.path("bracket", &[(a, 0.0), (b, 0.0)], false, "frontier");
    if fa == 0.0 {
        plane.mark(left, "path");
        return Some(a);
    }
    if fb == 0.0 {
        plane.mark(right, "path");
        return Some(b);
    }
    if same_sign(fa, fb) {
        plane.mark_all(&[left, right], "rejected");
        t.note("f(a) and f(b) have the same sign, so nothing says a root lies between them: bisection cannot start");
        return None;
    }

    let mut middle: Option<usize> = None;
    for step in 1..=limits.max_steps {
        let m = a + (b - a) / 2.0;
        let fm = value(coefficients, m);
        let point = match middle {
            None => plane.add_with(m, fm, "m", "diamond"),
            Some(point) => {
                plane.move_to(point, m, fm);
                point
            }
        };
        middle = Some(point);
        plane.probe(point);
        let error = (b - a) / 2.0; // the root lies in [a, b], so it is at most this far from m
        chart.add("error bound", step, fmath::log(error) / fmath::log(10.0));
        t.set("m", m);
        t.set("f(m)", fm);
        t.set("error bound", error);
        if fm == 0.0 || error <= limits.tolerance {
            plane.mark(point, "path");
            return Some(m);
        }
        // The sign test: the root is in whichever half still has a change of sign.
        if same_sign(fa, fm) {
            plane.path("dropped half", &[(a, 0.0), (m, 0.0)], false, "rejected");
            a = m;
            fa = fm;
            plane.move_to(left, a, fa);
        } else {
            plane.path("dropped half", &[(m, 0.0), (b, 0.0)], false, "rejected");
            b = m;
            fb = fm;
            plane.move_to(right, b, fb);
        }
        plane.path("bracket", &[(a, 0.0), (b, 0.0)], false, "frontier");
    }
    t.note(format!("Out of steps after {} halvings: the root is somewhere in the bracket", limits.max_steps));
    Some(a + (b - a) / 2.0)
}

pub fn run(input: &Json, t: &Tracer) {
    let coefficients = input["coefficients"].as_f64_vec();
    t.legend("frontier", "Bracket");
    let mut plane = t.plane("curve", &input["plane"]);
    let samples = 48;
    let mut curve = Vec::new();
    for k in 0..=samples {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * k as f64 / samples as f64;
        curve.push((x, value(&coefficients, x)));
    }
    plane.path("curve", &curve, false, None);
    plane.path("axis", &[(plane.x_min(), 0.0), (plane.x_max(), 0.0)], false, None);
    let chart = t.plot("error", &["error bound"], "step", "log10 error bound");
    let limits = Limits { tolerance: input["tolerance"].as_f64(), max_steps: input["max_steps"].as_i64() };
    bisect(&coefficients, input["a"].as_f64(), input["b"].as_f64(), &limits, &mut plane, &chart, t);
}
