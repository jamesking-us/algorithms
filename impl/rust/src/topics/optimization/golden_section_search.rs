//! Golden-section search: shrink a bracket around the minimum of a one-dimensional function, one new evaluation per step.

use algoviz::prelude::*;

/// 1/φ, where φ = (1 + √5) / 2 is the golden ratio. It is the one share of the bracket for
/// which the interior point that survives a step sits exactly where the next step needs it.
const INV_PHI: f64 = 0.6180339887498949;

/// The polynomial c0 + c1·x + c2·x² + ..., evaluated from the highest power down (Horner's rule).
fn value(coefficients: &[f64], x: f64) -> f64 {
    let mut total = 0.0;
    for &c in coefficients.iter().rev() {
        total = total * x + c;
    }
    total
}

/// Shrink [a, b] until it is narrower than the tolerance. Return its midpoint.
fn golden_section_search(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    coefficients: &[f64],
    bracket: (f64, f64),
    tolerance: f64,
    max_steps: i64,
) -> f64 {
    let (mut a, mut b) = bracket;
    let baseline = plane.y_min();
    let left = plane.add_with(a, baseline, "a", "diamond");
    let right = plane.add_with(b, baseline, "b", "diamond");
    plane.path("bracket", &[(a, baseline), (b, baseline)], false, "frontier");
    // Two interior points, each the golden share of the bracket in from one end.
    let mut c = b - INV_PHI * (b - a);
    let mut d = a + INV_PHI * (b - a);
    let mut fc = value(coefficients, c);
    let mut fd = value(coefficients, d);
    let inner_c = plane.add_with(c, fc, "c", "dot");
    plane.probe(inner_c);
    let inner_d = plane.add_with(d, fd, "d", "dot");
    plane.probe(inner_d);
    let mut evaluations = 2;
    t.set("evaluations", evaluations);
    chart.add("width", 0, b - a);

    for step in 1..=max_steps {
        if b - a < tolerance {
            break;
        }
        t.set("step", step);
        plane.pair(inner_c, inner_d);
        if fc < fd {
            // The minimum cannot lie right of d: d becomes the new right end, c the new d.
            b = d;
            plane.move_to(right, b, baseline);
            d = c;
            fd = fc;
            plane.move_to(inner_d, d, fd);
            c = b - INV_PHI * (b - a);
            fc = value(coefficients, c);
            plane.move_to(inner_c, c, fc);
            plane.probe(inner_c);
        } else {
            // The minimum cannot lie left of c: c becomes the new left end, d the new c.
            a = c;
            plane.move_to(left, a, baseline);
            c = d;
            fc = fd;
            plane.move_to(inner_c, c, fc);
            d = a + INV_PHI * (b - a);
            fd = value(coefficients, d);
            plane.move_to(inner_d, d, fd);
            plane.probe(inner_d);
        }
        evaluations += 1;
        t.set("evaluations", evaluations);
        plane.path("bracket", &[(a, baseline), (b, baseline)], false, "frontier");
        chart.add("width", step, b - a);
    }

    if b - a >= tolerance {
        t.note(format!("Reached the steps limit, {max_steps}"));
    }
    let middle = (a + b) / 2.0;
    let answer = plane.add_with(middle, value(coefficients, middle), "minimum", "diamond");
    plane.mark(answer, "path");
    t.set("minimum at", middle);
    middle
}

pub fn run(input: &Json, t: &Tracer) {
    let coefficients = input["coefficients"].as_f64_vec();
    let mut plane = t.plane("function", &input["plane"]);
    let a = input["bracket"][0].as_f64();
    let b = input["bracket"][1].as_f64();
    // The curve itself, for the reader. The search sees only the values it asks for.
    let samples = 48;
    let mut curve = Vec::new();
    for k in 0..=samples {
        let x = a + (b - a) * k as f64 / samples as f64;
        curve.push((x, value(&coefficients, x)));
    }
    plane.path("f(x)", &curve, false, None);
    let chart = t.plot("bracket", &["width"], "step", "width of the bracket");
    golden_section_search(
        &mut plane,
        &chart,
        t,
        &coefficients,
        (a, b),
        input["tolerance"].as_f64(),
        input["max_steps"].as_i64(),
    );
}
