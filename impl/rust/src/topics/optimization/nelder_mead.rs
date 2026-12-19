//! Nelder-Mead: move a triangle downhill by reflecting, expanding, contracting and shrinking it, using values alone.

use algoviz::prelude::*;

/// A surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)².
/// The first three terms make a tilted bowl; the last bends its floor into a curved valley along y = x².
struct Surface {
    cx: f64,
    cy: f64,
    a: f64,
    b: f64,
    c: f64,
    bend: f64,
}

const REFLECT: f64 = 1.0; // the reflected point is as far beyond the centroid as the worst corner is before it
const EXPAND: f64 = 2.0; // an expansion goes twice as far
const CONTRACT: f64 = 0.5; // a contraction goes half as far
const SHRINK: f64 = 0.5; // a shrink halves every corner's distance to the best one

/// The function to minimise. Lower is better.
fn value(s: &Surface, x: f64, y: f64) -> f64 {
    let dx = x - s.cx;
    let dy = y - s.cy;
    let ridge = y - x * x;
    s.a * dx * dx + s.b * dy * dy + s.c * dx * dy + s.bend * ridge * ridge
}

/// The corners from best (lowest value) to worst. Of equal values the earlier corner ranks higher.
fn ranking(values: &[f64; 3]) -> [usize; 3] {
    let mut order = [0, 1, 2];
    for i in 1..3 {
        let mut k = i;
        while k > 0 && values[order[k]] < values[order[k - 1]] {
            order.swap(k, k - 1);
            k -= 1;
        }
    }
    order
}

fn triangle(xs: &[f64; 3], ys: &[f64; 3]) -> [(f64, f64); 3] {
    [(xs[0], ys[0]), (xs[1], ys[1]), (xs[2], ys[2])]
}

/// Improve the triangle until its corners' values differ by less than the tolerance. Return the best corner.
fn nelder_mead(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    surface: &Surface,
    start: &Json,
    tolerance: f64,
    max_iterations: i64,
) -> (f64, f64) {
    let mut xs = [0.0; 3];
    let mut ys = [0.0; 3];
    let mut values = [0.0; 3];
    let mut corners = [0usize; 3];
    for k in 0..3 {
        xs[k] = start[k][0].as_f64();
        ys[k] = start[k][1].as_f64();
        corners[k] = plane.add_with(xs[k], ys[k], ["A", "B", "C"][k], "dot");
        plane.probe(corners[k]);
        values[k] = value(surface, xs[k], ys[k]);
    }
    plane.path("simplex", &triangle(&xs, &ys), true, None);
    let mut roles = ["idle", "idle", "idle"];
    let mut evaluations = 3;

    for iteration in 0..=max_iterations {
        let [best, middle, worst] = ranking(&values);
        // Colour the best and the worst corner, changing only the marks that are out of date.
        let wanted = [(best, "done"), (middle, "idle"), (worst, "active")];
        for (corner, role) in wanted {
            if roles[corner] != role {
                roles[corner] = role;
                plane.mark(corners[corner], role);
            }
        }
        chart.add("best value", iteration, values[best]);
        if values[worst] - values[best] < tolerance {
            t.note("The corners' values agree to within the tolerance: the triangle has closed in on a minimum");
            break;
        }
        if iteration == max_iterations {
            t.note(format!("Reached the iterations limit, {max_iterations}"));
            break;
        }
        t.set("iteration", iteration + 1);

        // Everything happens on the line from the worst corner through the centroid of the other two.
        let ox = (xs[best] + xs[middle]) / 2.0;
        let oy = (ys[best] + ys[middle]) / 2.0;
        let rx = ox + REFLECT * (ox - xs[worst]);
        let ry = oy + REFLECT * (oy - ys[worst]);
        let reflected = plane.add_with(rx, ry, "reflect", "diamond");
        plane.probe(reflected);
        let reflected_value = value(surface, rx, ry);
        evaluations += 1;
        let mut trials = vec![reflected];
        let mut new_x = rx;
        let mut new_y = ry;
        let mut new_value = reflected_value;
        let mut step = "reflect";

        if reflected_value < values[best] {
            // Better than every corner: this direction is good, so try going twice as far.
            let ex = ox + EXPAND * (rx - ox);
            let ey = oy + EXPAND * (ry - oy);
            let expanded = plane.add_with(ex, ey, "expand", "diamond");
            plane.probe(expanded);
            let expanded_value = value(surface, ex, ey);
            evaluations += 1;
            trials.push(expanded);
            if expanded_value < reflected_value {
                plane.mark(reflected, "rejected");
                new_x = ex;
                new_y = ey;
                new_value = expanded_value;
                step = "expand";
            } else {
                plane.mark(expanded, "rejected");
            }
        } else if reflected_value >= values[middle] {
            // No better than the middle corner: the step was too long. Try a point between.
            let (cx, cy, to_beat) = if reflected_value < values[worst] {
                // outside: halfway out towards the reflected point
                (ox + CONTRACT * (rx - ox), oy + CONTRACT * (ry - oy), reflected_value)
            } else {
                // inside: halfway back towards the worst corner
                (ox + CONTRACT * (xs[worst] - ox), oy + CONTRACT * (ys[worst] - oy), values[worst])
            };
            let contracted = plane.add_with(cx, cy, "contract", "diamond");
            plane.probe(contracted);
            let contracted_value = value(surface, cx, cy);
            evaluations += 1;
            trials.push(contracted);
            plane.mark(reflected, "rejected");
            if contracted_value < to_beat {
                new_x = cx;
                new_y = cy;
                new_value = contracted_value;
                step = "contract";
            } else {
                plane.mark(contracted, "rejected");
                step = "shrink";
            }
        }

        t.set("move", step);
        if step == "shrink" {
            // Nothing on the line helps: pull both other corners halfway towards the best one.
            plane.remove_all(&trials);
            for k in [middle, worst] {
                xs[k] = xs[best] + SHRINK * (xs[k] - xs[best]);
                ys[k] = ys[best] + SHRINK * (ys[k] - ys[best]);
                plane.move_to(corners[k], xs[k], ys[k]);
                plane.probe(corners[k]);
                values[k] = value(surface, xs[k], ys[k]);
                evaluations += 1;
            }
        } else {
            // The worst corner jumps to the accepted point.
            xs[worst] = new_x;
            ys[worst] = new_y;
            values[worst] = new_value;
            plane.move_to(corners[worst], new_x, new_y);
            plane.remove_all(&trials);
        }
        plane.path("simplex", &triangle(&xs, &ys), true, None);
        t.set("evaluations", evaluations);
    }

    let best = ranking(&values)[0];
    plane.mark(corners[best], "path");
    (xs[best], ys[best])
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
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(41, 41, |x, y| value(&surface, x, y), false);
    t.legend("done", "Best corner");
    t.legend("active", "Worst corner");
    t.note("Lower is better. The method sees only values at points, never a slope");
    let chart = t.plot("progress", &["best value"], "iteration", "value");
    nelder_mead(
        &mut plane,
        &chart,
        t,
        &surface,
        &input["start"],
        input["tolerance"].as_f64(),
        input["max_iterations"].as_i64(),
    );
}
