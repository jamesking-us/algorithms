//! Momentum and Adam: gradient descent that remembers its earlier steps, raced against the plain kind.

use algoviz::prelude::*;

/// A surface. With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴.
/// Positive a and b make a bowl. A negative b with a positive q makes a saddle:
/// a ridge along dy = 0 with a trough on either side of it.
struct Surface {
    cx: f64,
    cy: f64,
    a: f64,
    b: f64,
    q: f64,
}

/// The trail of each method is drawn in the colour its line has on the chart.
const TRAIL_COLOURS: [&str; 3] = ["tree", "active", "done"];

/// The function to minimise. Lower is better.
fn value(surface: &Surface, x: f64, y: f64) -> f64 {
    let dx = x - surface.cx;
    let dy = y - surface.cy;
    surface.a * dx * dx + surface.b * dy * dy + surface.q * dy * dy * dy * dy
}

/// The slope at a position: how fast the value rises along x and along y. It points uphill.
fn gradient(surface: &Surface, x: f64, y: f64) -> (f64, f64) {
    let dx = x - surface.cx;
    let dy = y - surface.cy;
    (2.0 * surface.a * dx, 2.0 * surface.b * dy + 4.0 * surface.q * dy * dy * dy)
}

/// A way of turning the gradient where it stands into the step to take.
trait Method {
    fn step(&mut self, gx: f64, gy: f64) -> (f64, f64);
}

/// Plain gradient descent: every step is the rate times the gradient, downhill.
struct Plain {
    rate: f64,
}

impl Method for Plain {
    fn step(&mut self, gx: f64, gy: f64) -> (f64, f64) {
        (-self.rate * gx, -self.rate * gy)
    }
}

/// Gradient descent with a velocity: each step keeps a fraction of the step before it.
struct Momentum {
    rate: f64,
    keep: f64,
    vx: f64,
    vy: f64,
}

impl Method for Momentum {
    fn step(&mut self, gx: f64, gy: f64) -> (f64, f64) {
        // Slopes that keep their sign add up; slopes that keep changing sign cancel.
        self.vx = self.keep * self.vx - self.rate * gx;
        self.vy = self.keep * self.vy - self.rate * gy;
        (self.vx, self.vy)
    }
}

/// Adam: for each coordinate, a running mean of the slope divided by its typical size.
struct Adam {
    rate: f64,
    beta1: f64,
    beta2: f64,
    epsilon: f64,
    mean: [f64; 2],   // running mean of each slope
    square: [f64; 2], // running mean of each slope squared
    weight1: f64,     // beta1 to the power of the number of steps taken
    weight2: f64,     // beta2 to the same power
}

impl Method for Adam {
    fn step(&mut self, gx: f64, gy: f64) -> (f64, f64) {
        self.weight1 *= self.beta1;
        self.weight2 *= self.beta2;
        let slopes = [gx, gy];
        let mut moves = [0.0, 0.0];
        for k in 0..2 {
            let slope = slopes[k];
            self.mean[k] = self.beta1 * self.mean[k] + (1.0 - self.beta1) * slope;
            self.square[k] = self.beta2 * self.square[k] + (1.0 - self.beta2) * slope * slope;
            // Both means start at zero, which drags them low at first. Dividing by one
            // minus the weight undoes exactly that.
            let mean = self.mean[k] / (1.0 - self.weight1);
            let square = self.square[k] / (1.0 - self.weight2);
            moves[k] = -self.rate * mean / (square.sqrt() + self.epsilon);
        }
        (moves[0], moves[1])
    }
}

/// Where the race starts, when a method has settled, and how long the race may last.
#[derive(Clone, Copy)]
struct Course {
    start: (f64, f64),
    tolerance: f64,
    max_steps: i64,
}

/// Run every method from the same start, one step each in turn. Return where each one ends.
///
/// A method has settled, and takes no more steps, once the slope where it stands is below the tolerance.
fn race(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    surface: &Surface,
    names: &[&str],
    methods: &mut [Box<dyn Method>],
    course: &Course,
) -> Vec<(f64, f64)> {
    let Course { start, tolerance, max_steps } = *course;
    let count = methods.len();
    let mut xs = vec![start.0; count];
    let mut ys = vec![start.1; count];
    let mut settled = vec![false; count];
    let mut points = Vec::new();
    for k in 0..count {
        let point = plane.add_with(xs[k], ys[k], names[k], "dot");
        plane.group(point, k);
        plane.path(&format!("{} trail", names[k]), &[(xs[k], ys[k])], false, TRAIL_COLOURS[k % 3]);
        chart.add(names[k], 0, value(surface, xs[k], ys[k]));
        points.push(point);
    }

    let mut running = count;
    for step in 1..=max_steps {
        if running == 0 {
            break;
        }
        t.set("step", step);
        for k in 0..count {
            if settled[k] {
                continue;
            }
            let (gx, gy) = gradient(surface, xs[k], ys[k]);
            if (gx * gx + gy * gy).sqrt() < tolerance {
                settled[k] = true;
                running -= 1;
                t.set(format!("{} settled after", names[k]), step - 1);
                continue;
            }

            let (dx, dy) = methods[k].step(gx, gy);
            // A step that would leave the map stops at its edge.
            xs[k] = (xs[k] + dx).max(plane.x_min()).min(plane.x_max());
            ys[k] = (ys[k] + dy).max(plane.y_min()).min(plane.y_max());
            plane.move_to(points[k], xs[k], ys[k]);
            plane.extend(&format!("{} trail", names[k]), xs[k], ys[k]);
            chart.add(names[k], step, value(surface, xs[k], ys[k]));
        }
    }

    (0..count).map(|k| (xs[k], ys[k])).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    let shape = &input["surface"];
    let surface = Surface {
        cx: shape[0].as_f64(),
        cy: shape[1].as_f64(),
        a: shape[2].as_f64(),
        b: shape[3].as_f64(),
        q: shape[4].as_f64(),
    };
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(33, 33, |x, y| value(&surface, x, y), false);
    t.note("Lower is better: all three methods start together and look for the lowest ground");
    let names = ["plain", "momentum", "Adam"];
    let chart = t.plot("value", &names, "step", "value");
    let mut methods: Vec<Box<dyn Method>> = vec![
        Box::new(Plain { rate: input["rate"].as_f64() }),
        Box::new(Momentum { rate: input["rate"].as_f64(), keep: input["momentum"].as_f64(), vx: 0.0, vy: 0.0 }),
        Box::new(Adam {
            rate: input["adam_rate"].as_f64(),
            beta1: input["beta1"].as_f64(),
            beta2: input["beta2"].as_f64(),
            epsilon: input["epsilon"].as_f64(),
            mean: [0.0, 0.0],
            square: [0.0, 0.0],
            weight1: 1.0,
            weight2: 1.0,
        }),
    ];
    race(
        &mut plane,
        &chart,
        t,
        &surface,
        &names,
        &mut methods,
        &Course {
            start: (input["start"][0].as_f64(), input["start"][1].as_f64()),
            tolerance: input["tolerance"].as_f64(),
            max_steps: input["max_steps"].as_i64(),
        },
    );
}
