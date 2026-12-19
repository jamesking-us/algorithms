//! Hamiltonian Monte Carlo: draw samples from a density by sliding across it like a frictionless puck.
//!
//! The density p(q) becomes a landscape of height U(q) = -log p(q). Each step gives the puck a random push (a momentum
//! drawn from a normal distribution), follows its motion for L leapfrog steps of size eps, and accepts the end point
//! with probability exp(H_start - H_end), where H = U(q) + |momentum|^2 / 2 is the total energy. Exact motion keeps H
//! fixed, so almost every proposal is accepted however far it travels; the leapfrog's error decides the rest. A
//! random-walk Metropolis-Hastings chain runs on the same density for comparison.

use algoviz::prelude::*;

type Path = Vec<(f64, f64)>;

/// -log of an unnormalised density on the plane, and its gradient.
struct Target {
    banana: bool,
    rho: f64,
    bend: f64,
    width: f64,
}

impl Target {
    fn new(spec: &Json) -> Target {
        let banana = spec["kind"].as_str() == "banana";
        Target {
            banana,
            rho: if banana { 0.0 } else { spec["rho"].as_f64() },
            bend: if banana { spec["bend"].as_f64() } else { 0.0 },
            width: if banana { spec["width"].as_f64() } else { 1.0 },
        }
    }

    /// U(x, y). A correlated normal: (x² - 2ρxy + y²) / (2(1 - ρ²)). A banana: x²/2 + (y - b(x² - 1))² / (2w²).
    fn energy(&self, x: f64, y: f64) -> f64 {
        if self.banana {
            let bent = y - self.bend * (x * x - 1.0);
            return x * x / 2.0 + bent * bent / (2.0 * self.width * self.width);
        }
        (x * x - 2.0 * self.rho * x * y + y * y) / (2.0 * (1.0 - self.rho * self.rho))
    }

    fn gradient(&self, x: f64, y: f64) -> (f64, f64) {
        if self.banana {
            let bent = (y - self.bend * (x * x - 1.0)) / (self.width * self.width);
            return (x - 2.0 * self.bend * x * bent, bent);
        }
        let scale = 1.0 - self.rho * self.rho;
        ((x - self.rho * y) / scale, (y - self.rho * x) / scale)
    }

    fn density(&self, x: f64, y: f64) -> f64 {
        fmath::exp(-self.energy(x, y))
    }
}

/// A half step of momentum, then alternating full steps of position and momentum, then a last half step.
/// Returns the positions visited; px and py end as the final momentum.
fn leapfrog(target: &Target, mut x: f64, mut y: f64, px: &mut f64, py: &mut f64, eps: f64, steps: i64) -> Path {
    let mut path = vec![(x, y)];
    let mut slope = target.gradient(x, y);
    *px -= eps / 2.0 * slope.0;
    *py -= eps / 2.0 * slope.1;
    for step in 0..steps {
        x += eps * *px;
        y += eps * *py;
        path.push((x, y));
        slope = target.gradient(x, y);
        if step < steps - 1 {
            *px -= eps * slope.0;
            *py -= eps * slope.1;
        }
    }
    *px -= eps / 2.0 * slope.0;
    *py -= eps / 2.0 * slope.1;
    path
}

/// Accept with probability min(1, exp(log_ratio)). A uniform number is drawn every time, accepted or not.
fn accepted(prng: &mut Prng, log_ratio: f64) -> bool {
    let u = prng.next_double();
    log_ratio >= 0.0 || u < fmath::exp(log_ratio)
}

/// Newton's method for the square root: the same steps in every language.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut guess = if x > 1.0 { x } else { 1.0 };
    for _ in 0..80 {
        let better = 0.5 * (guess + x / guess);
        if better >= guess {
            break;
        }
        guess = better;
    }
    guess
}

/// The average distance from one sample to the next; a rejection counts as a jump of zero.
fn mean_jump(xs: &[f64], ys: &[f64]) -> f64 {
    let mut total = 0.0;
    for k in 1..xs.len() {
        let dx = xs[k] - xs[k - 1];
        let dy = ys[k] - ys[k - 1];
        total += square_root(dx * dx + dy * dy);
    }
    total / (xs.len() - 1) as f64
}

/// The correlation between each sample's x and the next one's: near 1 means the chain barely moves.
fn lag_one(values: &[f64]) -> f64 {
    let mut mean = 0.0;
    for &v in values {
        mean += v;
    }
    mean /= values.len() as f64;
    let mut top = 0.0;
    let mut bottom = 0.0;
    for k in 0..values.len() {
        bottom += (values[k] - mean) * (values[k] - mean);
        if k > 0 {
            top += (values[k] - mean) * (values[k - 1] - mean);
        }
    }
    if bottom > 0.0 { top / bottom } else { 1.0 }
}

/// A non-negative number as text with one decimal, the same in every language.
fn one_place(x: f64) -> String {
    let tenths = (x * 10.0 + 0.5) as i64;
    format!("{}.{}", tenths / 10, tenths % 10)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let target = Target::new(&input["target"]);
    let eps = input["eps"].as_f64();
    let steps = input["steps"].as_i64();
    let walk = input["walk"].as_f64();
    let samples = input["samples"].as_i64();
    t.legend("path", "Accepted trajectory");
    t.legend("rejected", "Rejected trajectory");

    let mut plane = t.plane("target density", &input["plane"]);
    plane.set_field(31, 31, |x, y| target.density(x, y), false);
    let chart = t.plot("x of each sample", &["HMC", "random walk"], "sample", "x");
    let start_x = input["start"][0].as_f64();
    let start_y = input["start"][1].as_f64();
    let mut hx = vec![start_x];
    let mut hy = vec![start_y];
    let mut wx = vec![start_x];
    let mut wy = vec![start_y];
    let first = plane.add(start_x, start_y);
    plane.group(first, 0);
    let mut hmc_accepted = 0;
    let mut walk_accepted = 0;
    let mut worst = 0.0;
    t.set("step size", eps);
    t.set("leapfrog steps", steps);
    for n in 1..=samples {
        // HMC: a random push, a simulated slide, then accept or reject the end of the slide.
        let mut x = hx[hx.len() - 1];
        let mut y = hy[hy.len() - 1];
        let mut px = prng.next_gaussian();
        let mut py = prng.next_gaussian();
        let start = target.energy(x, y) + (px * px + py * py) / 2.0;
        let path = leapfrog(&target, x, y, &mut px, &mut py, eps, steps);
        let (end_x, end_y) = path[path.len() - 1];
        let end = target.energy(end_x, end_y) + (px * px + py * py) / 2.0;
        let error = end - start;
        t.set("energy error", error);
        if (if error >= 0.0 { error } else { -error }) > (if worst >= 0.0 { worst } else { -worst }) {
            worst = error;
        }
        if accepted(&mut prng, start - end) {
            plane.path("trajectory", &path, false, "path");
            let point = plane.add(end_x, end_y);
            plane.group(point, 0);
            hx.push(end_x);
            hy.push(end_y);
            hmc_accepted += 1;
        } else {
            plane.path("trajectory", &path, false, "rejected");
            hx.push(x);
            hy.push(y);
        }
        chart.add("HMC", n, hx[hx.len() - 1]);

        // Random-walk Metropolis-Hastings: a small random step, kept with probability p(new) / p(old).
        x = wx[wx.len() - 1];
        y = wy[wy.len() - 1];
        let dx = prng.next_gaussian();
        let dy = prng.next_gaussian();
        let new_x = x + walk * dx;
        let new_y = y + walk * dy;
        if accepted(&mut prng, target.energy(x, y) - target.energy(new_x, new_y)) {
            let point = plane.add_with(new_x, new_y, None, "diamond");
            plane.group(point, 1);
            wx.push(new_x);
            wy.push(new_y);
            walk_accepted += 1;
        } else {
            wx.push(x);
            wy.push(y);
        }
        chart.add("random walk", n, wx[wx.len() - 1]);
    }

    let mut table = t.table("chains", &["HMC", "random walk"], &["accepted %", "mean jump", "lag-1 correlation of x"]);
    table.set(0, 0, 100 * hmc_accepted / samples);
    table.set(1, 0, 100 * walk_accepted / samples);
    let hmc_jump = mean_jump(&hx, &hy);
    let walk_jump = mean_jump(&wx, &wy);
    table.set_real(0, 1, hmc_jump);
    table.set_real(1, 1, walk_jump);
    table.set_real(0, 2, lag_one(&hx));
    table.set_real(1, 2, lag_one(&wx));
    t.set("largest energy error", worst);
    if hmc_accepted * 2 < samples {
        t.note(format!(
            "Only {hmc_accepted} of {samples} trajectories accepted: with steps this large the leapfrog does not keep \
             the energy, the error grows, and exp(H_start - H_end) is tiny"
        ));
    } else if walk_jump == 0.0 {
        t.note("Every random-walk proposal was rejected: that chain never left its starting point");
    } else if hmc_jump > 2.0 * walk_jump {
        t.note(format!(
            "Each HMC sample costs {steps} gradient evaluations but moves on average {} times as far as a random-walk \
             step",
            one_place(hmc_jump / walk_jump)
        ));
    } else {
        t.note(format!(
            "With L = {steps} the slide is too short to go anywhere: HMC moves barely further than the random walk, \
             and its samples stay strongly correlated"
        ));
    }
}
