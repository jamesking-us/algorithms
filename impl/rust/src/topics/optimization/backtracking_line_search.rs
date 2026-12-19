//! Backtracking line search: halve a trial step until it lowers the function by enough (the Armijo condition),
//! then take it.

use algoviz::prelude::*;

/// A surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)²:
/// a tilted bowl whose floor the last term bends.
struct Surface {
    cx: f64,
    cy: f64,
    a: f64,
    b: f64,
    c: f64,
    bend: f64,
}

const SAMPLES: i64 = 32; // points on the drawn slice
const MAX_HALVINGS: i64 = 30;

/// The function to minimise. Lower is better.
fn value(s: &Surface, x: f64, y: f64) -> f64 {
    let dx = x - s.cx;
    let dy = y - s.cy;
    let ridge = y - x * x;
    s.a * dx * dx + s.b * dy * dy + s.c * dx * dy + s.bend * ridge * ridge
}

/// The slope along x and along y.
fn gradient(s: &Surface, x: f64, y: f64) -> (f64, f64) {
    let dx = x - s.cx;
    let dy = y - s.cy;
    let ridge = y - x * x;
    (2.0 * s.a * dx + s.c * dy - 4.0 * s.bend * x * ridge, 2.0 * s.b * dy + s.c * dx + 2.0 * s.bend * ridge)
}

fn clamp(v: f64, low: f64, high: f64) -> f64 {
    v.max(low).min(high)
}

/// Where the descent starts and how it is tuned.
struct Descent {
    start: (f64, f64),
    first_step: f64,
    sufficient: f64,
    tolerance: f64,
    max_steps: i64,
}

/// Gradient descent whose every step length is found by backtracking. Return where it stops.
///
/// The slice shows the function along the downhill direction, rescaled so that the first trial step is 1
/// wide and the drop the slope predicts for it is 1 deep: the tangent line always runs from (0, 0) to
/// (1, −1), and the Armijo line from (0, 0) to (1, −sufficient).
fn descend(
    landscape: &mut TracedPlane,
    slice: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    surface: &Surface,
    descent: &Descent,
) -> (f64, f64) {
    let Descent { start, first_step, sufficient, tolerance, max_steps } = *descent;
    let (mut x, mut y) = start;
    let walker = landscape.add_with(x, y, "x", "dot");
    landscape.path("trail", &[(x, y)], false, "path");
    let mut here = value(surface, x, y);
    chart.add("value", 0, here);
    let limit = tolerance * tolerance; // compare squared slopes, so no square root is needed
    let mut trials: Vec<usize> = Vec::new();
    let mut evaluations = 0;

    for step in 1..=max_steps {
        landscape.probe(walker);
        let (gx, gy) = gradient(surface, x, y);
        let slope2 = gx * gx + gy * gy; // the slope along the downhill direction is −slope2
        if slope2 < limit {
            t.note("The slope is below the tolerance: stop");
            return (x, y);
        }
        t.set("step", step);
        slice.remove_all(&trials);
        trials.clear();
        let scale = first_step * slope2; // the drop the tangent predicts for the first trial step
        let mut curve = Vec::new();
        for k in 0..=SAMPLES {
            let share = k as f64 / SAMPLES as f64;
            let along = value(surface, x - first_step * share * gx, y - first_step * share * gy);
            curve.push((share, clamp((along - here) / scale, slice.y_min(), slice.y_max())));
        }
        slice.path("f along the step", &curve, false, None);

        let mut alpha = first_step;
        let mut halvings = 0;
        let trial = landscape.add_with(x, y, "trial", "diamond");
        let mut tx;
        let mut ty;
        let mut there;
        loop {
            tx = x - alpha * gx;
            ty = y - alpha * gy;
            landscape.move_to(
                trial,
                clamp(tx, landscape.x_min(), landscape.x_max()),
                clamp(ty, landscape.y_min(), landscape.y_max()),
            );
            there = value(surface, tx, ty);
            evaluations += 1;
            let point = slice.add_with(
                alpha / first_step,
                clamp((there - here) / scale, slice.y_min(), slice.y_max()),
                None,
                "diamond",
            );
            slice.probe(point);
            trials.push(point);
            // Armijo: the step must achieve at least a fixed share of the drop the slope promises.
            if there <= here - sufficient * alpha * slope2 {
                slice.mark(point, "done");
                break;
            }
            slice.mark(point, "rejected");
            if halvings == MAX_HALVINGS {
                t.note("The step has shrunk to nothing without enough decrease: stop");
                landscape.remove(trial);
                return (x, y);
            }
            alpha /= 2.0;
            halvings += 1;
        }
        t.set("halvings", halvings);
        t.set("step size", alpha);
        t.set("evaluations", evaluations);
        landscape.remove(trial);
        x = tx;
        y = ty;
        here = there;
        landscape.move_to(walker, x, y);
        landscape.extend("trail", x, y);
        chart.add("value", step, here);
    }

    t.note(format!("Reached the steps limit, {max_steps}"));
    (x, y)
}

pub fn run(input: &Json, t: &Tracer) {
    let shape = &input["surface"];
    let surface = Surface {
        cx: shape[0].as_f64(),
        cy: shape[1].as_f64(),
        a: shape[2].as_f64(),
        b: shape[3].as_f64(),
        c: shape[4].as_f64(),
        bend: shape[5].as_f64(),
    };
    let mut landscape = t.plane("landscape", &input["plane"]);
    landscape.set_field(41, 41, |x, y| value(&surface, x, y), false);
    let mut slice = t.plane("slice", &input["slice"]);
    let sufficient = input["sufficient"].as_f64();
    slice.path("tangent", &[(0.0, 0.0), (1.0, -1.0)], false, None);
    slice.path("Armijo line", &[(0.0, 0.0), (1.0, -sufficient)], false, "frontier");
    t.legend("frontier", "Armijo line");
    t.legend("done", "Accepted step");
    t.note("Lower is better. Each step goes downhill; the slice below shows the function along that direction");
    let chart = t.plot("value", &["value"], "step", "value");
    let descent = Descent {
        start: (input["start"][0].as_f64(), input["start"][1].as_f64()),
        first_step: input["first_step"].as_f64(),
        sufficient,
        tolerance: input["tolerance"].as_f64(),
        max_steps: input["max_steps"].as_i64(),
    };
    descend(&mut landscape, &mut slice, &chart, t, &surface, &descent);
}
