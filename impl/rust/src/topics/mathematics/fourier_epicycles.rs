//! Fourier epicycles: redraw a closed outline with a chain of rotating circles.
//!
//! Read the outline's n points as complex numbers z = x + iy and take their discrete Fourier transform by
//! the direct sum. Coefficient c_k is a circle: its size is the radius, its angle is where the radius
//! starts, and k is how many times it turns while the outline is traced once (backwards for the upper half
//! of the k). Joined tip to tail and all turning at once, the n circles pass through every point. Keeping
//! only the largest few gives the closest outline that so few circles can draw.

use algoviz::prelude::*;

const TAU: f64 = std::f64::consts::TAU;
const ROWS: usize = 8; // how many of the largest circles the table lists
// its columns
const TURNS: usize = 0;
const RADIUS: usize = 1;

type Points = Vec<(f64, f64)>;

/// The square root by Newton's iteration, written out so that all four languages get the same digits.
///
/// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
/// sizes met here. In your own code, call the library's sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..60 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// A number that is not negative, to two decimal places.
fn two_places(value: f64) -> String {
    let hundredths = (value * 100.0 + 0.5) as i64;
    format!("{}.{}{}", hundredths / 100, hundredths / 10 % 10, hundredths % 10)
}

/// The transform of an outline, and the circles it stands for, largest first.
struct Epicycles {
    xs: Vec<f64>,
    ys: Vec<f64>,
    n: i64,
    re: Vec<f64>,
    im: Vec<f64>,
    order: Vec<usize>,
}

impl Epicycles {
    fn new(xs: Vec<f64>, ys: Vec<f64>) -> Epicycles {
        let n = xs.len() as i64;
        let mut epicycles = Epicycles { xs, ys, n, re: Vec::new(), im: Vec::new(), order: Vec::new() };
        epicycles.transform();
        // The circles in order of size. Coefficient 0 does not turn: it is the centre everything hangs from.
        let mut order: Vec<usize> = (1..n as usize).collect();
        order.sort_by(|&a, &b| {
            let size_a = epicycles.size2(a);
            let size_b = epicycles.size2(b);
            if size_a != size_b {
                return size_b.partial_cmp(&size_a).unwrap();
            }
            a.cmp(&b)
        });
        epicycles.order = order;
        epicycles
    }

    /// The squared radius of circle k.
    fn size2(&self, k: usize) -> f64 {
        self.re[k] * self.re[k] + self.im[k] * self.im[k]
    }

    /// How often circle k turns per trip round the outline: the upper half of the k turn backwards.
    fn turns(&self, k: usize) -> i64 {
        let k = k as i64;
        if k <= self.n / 2 { k } else { k - self.n }
    }

    /// The joints of the chain of the largest `circles` circles, `step` of `steps` of the way round:
    /// the centre, then the end of each radius in turn. The last joint is the pen.
    fn chain(&self, circles: usize, step: i64, steps: i64) -> Points {
        let mut x = self.re[0];
        let mut y = self.im[0];
        let mut joints = vec![(x, y)];
        let count = circles.min(self.order.len());
        for &k in &self.order[..count] {
            let turning = self.turns(k);
            let forward = if turning >= 0 { turning } else { -turning };
            let angle = TAU * (forward * step % steps) as f64 / steps as f64;
            let c = fmath::cos(angle);
            let sine = fmath::sin(angle);
            let s = if turning >= 0 { sine } else { -sine };
            x += self.re[k] * c - self.im[k] * s; // (re + i im)(c + is)
            y += self.re[k] * s + self.im[k] * c;
            joints.push((x, y));
        }
        joints
    }

    /// The root-mean-square distance from the outline's points to where the pen is at their moments.
    fn error(&self, circles: usize) -> f64 {
        let mut total = 0.0;
        for j in 0..self.n {
            let pen = *self.chain(circles, j, self.n).last().unwrap();
            let at = j as usize;
            total += (pen.0 - self.xs[at]) * (pen.0 - self.xs[at]) + (pen.1 - self.ys[at]) * (pen.1 - self.ys[at]);
        }
        square_root(total / self.n as f64)
    }

    /// c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n), for every k.
    fn transform(&mut self) {
        let n = self.n;
        for k in 0..n {
            let mut sum_re = 0.0;
            let mut sum_im = 0.0;
            for j in 0..n {
                let at = j as usize;
                let angle = TAU * (k * j % n) as f64 / n as f64;
                let c = fmath::cos(angle);
                let s = fmath::sin(angle);
                sum_re += self.xs[at] * c + self.ys[at] * s; // (x + iy)(c - is)
                sum_im += self.ys[at] * c - self.xs[at] * s;
            }
            self.re.push(sum_re / n as f64);
            self.im.push(sum_im / n as f64);
        }
    }
}

/// The smallest of some numbers.
fn smallest(values: &[f64]) -> f64 {
    let mut best = values[0];
    for &v in &values[1..] {
        if v < best {
            best = v;
        }
    }
    best
}

/// The largest of some numbers.
fn largest(values: &[f64]) -> f64 {
    let mut best = values[0];
    for &v in &values[1..] {
        if v > best {
            best = v;
        }
    }
    best
}

/// How far (x, y) lies outside the smallest upright box round the outline; 0 if it is inside.
fn outside(xs: &[f64], ys: &[f64], x: f64, y: f64) -> f64 {
    let gaps = [smallest(xs) - x, x - largest(xs), smallest(ys) - y, y - largest(ys)];
    let mut over = 0.0;
    for gap in gaps {
        if gap > over {
            over = gap;
        }
    }
    over
}

/// How to turn the chain: once round in `steps` steps, drawing the arm every `arm_every` steps.
struct Drawing {
    steps: i64,
    arm_every: i64,
}

/// Turn the chain once, drawing it every few steps and the pen's path at every step.
/// Returns how far the pen strays outside the outline's box.
fn draw(epicycles: &Epicycles, circles: usize, drawing: &Drawing, plane: &TracedPlane) -> f64 {
    plane.path("pen", &[], false, "path");
    let mut strayed = 0.0;
    for step in 0..=drawing.steps {
        let joints = epicycles.chain(circles, step % drawing.steps, drawing.steps);
        if step % drawing.arm_every == 0 {
            plane.path("chain", &joints, false, "active");
        }
        let (x, y) = *joints.last().unwrap();
        plane.extend("pen", x, y);
        let over = outside(&epicycles.xs, &epicycles.ys, x, y);
        if over > strayed {
            strayed = over;
        }
    }
    strayed
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Chain of radii");
    t.legend("path", "Path of the pen");
    t.legend("done", "Circle in use");
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    let mut outline = Points::new();
    for p in input["points"].as_array() {
        xs.push(p[0].as_f64());
        ys.push(p[1].as_f64());
        outline.push((p[0].as_f64(), p[1].as_f64()));
    }
    let plane = t.plane("drawing", &input["plane"]);
    plane.path("outline", &outline, true, None);
    let count = xs.len();
    let epicycles = Epicycles::new(xs, ys);
    let rows = ROWS.min(count - 1);
    let mut names = Vec::new();
    for i in 0..rows {
        names.push((i + 1).to_string());
    }
    let mut table = t.table("circles", &names, &["turns", "radius"]);
    let chart = t.plot("error", &["rms error"], "circles", "distance");
    t.set("points", count);
    for i in 0..rows {
        let k = epicycles.order[i];
        table.set(i, TURNS, epicycles.turns(k));
        let radius = square_root(epicycles.size2(k));
        table.set_real(i, RADIUS, (radius * 100.0 + 0.5) as i64 as f64 / 100.0); // to two places
    }
    chart.add("rms error", 0, epicycles.error(0));
    let drawing = Drawing { steps: input["steps"].as_i64(), arm_every: input["arm_every"].as_i64() };
    let mut used = 0;
    for item in input["circles"].as_array() {
        let circles = item.as_usize();
        t.set("circles", circles);
        for i in used..circles.min(rows) {
            table.mark(i, TURNS, "done");
        }
        for i in circles.min(rows)..used {
            table.mark(i, TURNS, "idle");
        }
        used = circles.min(rows);
        let strayed = draw(&epicycles, circles, &drawing, &plane);
        chart.add("rms error", circles, epicycles.error(circles));
        t.set("furthest outside the outline's box", two_places(strayed));
    }
}
