//! Gradient descent: walk downhill, each step in proportion to the slope, until the ground is flat.

use algoviz::prelude::*;

/// A bowl: its lowest point (cx, cy) and how steeply it rises along x (a) and along y (b).
struct Bowl {
    cx: f64,
    cy: f64,
    a: f64,
    b: f64,
}

/// The function to minimise: zero at the bowl's centre and rising in every direction. Lower is better.
fn value(bowl: &Bowl, x: f64, y: f64) -> f64 {
    let dx = x - bowl.cx;
    let dy = y - bowl.cy;
    bowl.a * dx * dx + bowl.b * dy * dy
}

/// The slope at a position: how fast the value rises along x and along y. It points uphill.
fn gradient(bowl: &Bowl, x: f64, y: f64) -> (f64, f64) {
    (2.0 * bowl.a * (x - bowl.cx), 2.0 * bowl.b * (y - bowl.cy))
}

/// How the walk is tuned.
#[derive(Clone, Copy)]
struct Descent {
    rate: f64,
    tolerance: f64,
    max_steps: i64,
}

/// Step downhill from the start until the slope is below the tolerance or the steps run out.
fn gradient_descent(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    bowl: &Bowl,
    start: (f64, f64),
    descent: &Descent,
) -> (f64, f64) {
    let Descent { rate, tolerance, max_steps } = *descent;
    let (mut x, mut y) = start;
    let guess = plane.add_with(x, y, "guess", "dot");
    plane.path("trail", &[(x, y)], false, None);
    chart.add("value", 0, value(bowl, x, y));

    for step in 1..=max_steps {
        t.set("step", step);
        plane.probe(guess);
        let (gx, gy) = gradient(bowl, x, y);
        let slope = (gx * gx + gy * gy).sqrt();
        t.set("slope", slope);
        if slope < tolerance {
            plane.mark(guess, "done");
            return (x, y);
        }

        // Step against the gradient: downhill, and further where the ground is steeper.
        x -= rate * gx;
        y -= rate * gy;
        // A step that would leave the map stops at its edge.
        x = x.max(plane.x_min()).min(plane.x_max());
        y = y.max(plane.y_min()).min(plane.y_max());
        plane.move_to(guess, x, y);
        plane.extend("trail", x, y);
        chart.add("value", step, value(bowl, x, y));
    }

    t.note("Out of steps, and the ground here is still not flat");
    (x, y)
}

pub fn run(input: &Json, t: &Tracer) {
    let shape = &input["bowl"];
    let bowl = Bowl { cx: shape[0].as_f64(), cy: shape[1].as_f64(), a: shape[2].as_f64(), b: shape[3].as_f64() };
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(33, 33, |x, y| value(&bowl, x, y), true);
    t.note("On this landscape lower is better: the aim is the bottom of the bowl");
    let chart = t.plot("value", &["value"], "step", "value");
    gradient_descent(
        &mut plane,
        &chart,
        t,
        &bowl,
        (input["start"][0].as_f64(), input["start"][1].as_f64()),
        &Descent {
            rate: input["rate"].as_f64(),
            tolerance: input["tolerance"].as_f64(),
            max_steps: input["max_steps"].as_i64(),
        },
    );
}
