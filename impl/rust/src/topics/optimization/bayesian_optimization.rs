//! Bayesian optimization: look for the highest point of a function that is expensive to evaluate. Fit a
//! Gaussian process to the points tried so far, which gives a mean and an uncertainty everywhere; evaluate
//! next where mean plus a multiple of the uncertainty is highest; repeat.

use algoviz::prelude::*;

type Matrix = Vec<Vec<f64>>;
type Line = Vec<(f64, f64)>;

struct Bump {
    centre: f64,
    width: f64,
    height: f64,
}

/// Newton's method, written out so that every language computes the same digits: start above the root and
/// step down until the steps stop getting smaller.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut root = if x > 1.0 { x } else { 1.0 };
    loop {
        let closer = 0.5 * (root + x / root);
        if closer >= root {
            return root;
        }
        root = closer;
    }
}

/// The function being optimised: a sum of bell-shaped bumps, each given as centre, width and height.
fn objective(bumps: &[Bump], x: f64) -> f64 {
    let mut total = 0.0;
    for bump in bumps {
        let z = (x - bump.centre) / bump.width;
        total += bump.height * fmath::exp(-z * z);
    }
    total
}

/// How strongly the values at two points are expected to agree: signal^2 when they coincide, falling off
/// with distance on the scale of `length`.
fn kernel(a: f64, b: f64, length: f64, signal: f64) -> f64 {
    let d = (a - b) / length;
    signal * signal * fmath::exp(-0.5 * d * d)
}

/// The lower triangle L with L times its transpose equal to a symmetric positive definite matrix.
fn cholesky(matrix: &Matrix) -> Matrix {
    let n = matrix.len();
    let mut lower = vec![vec![0.0; n]; n];
    for i in 0..n {
        for j in 0..=i {
            let mut total = matrix[i][j];
            for k in 0..j {
                total -= lower[i][k] * lower[j][k];
            }
            if i == j {
                lower[i][j] = square_root(total);
            } else {
                lower[i][j] = total / lower[j][j];
            }
        }
    }
    lower
}

/// Solve L y = b from the top row down.
fn solve_lower(lower: &Matrix, b: &[f64]) -> Vec<f64> {
    let n = b.len();
    let mut y = vec![0.0; n];
    for i in 0..n {
        let mut total = b[i];
        for k in 0..i {
            total -= lower[i][k] * y[k];
        }
        y[i] = total / lower[i][i];
    }
    y
}

/// Solve L^T x = y from the bottom row up.
fn solve_upper(lower: &Matrix, y: &[f64]) -> Vec<f64> {
    let n = y.len();
    let mut x = vec![0.0; n];
    for i in (0..n).rev() {
        let mut total = y[i];
        for k in i + 1..n {
            total -= lower[k][i] * x[k];
        }
        x[i] = total / lower[i][i];
    }
    x
}

/// The shape of the Gaussian process: its length scale, its signal size and the jitter on its diagonal.
#[derive(Clone, Copy)]
struct Prior {
    length: f64,
    signal: f64,
    jitter: f64,
}

/// A Gaussian process fitted to the evaluations so far: a cheap stand-in for the expensive function that
/// says, for any x, what the value probably is and how unsure that guess is.
struct Surrogate {
    xs: Vec<f64>,
    length: f64,
    signal: f64,
    lower: Matrix,
    weights: Vec<f64>,
}

impl Surrogate {
    fn new(xs: &[f64], ys: &[f64], prior: Prior) -> Surrogate {
        let Prior { length, signal, jitter } = prior;
        let n = xs.len();
        let mut matrix = vec![vec![0.0; n]; n];
        for i in 0..n {
            for j in 0..n {
                matrix[i][j] = kernel(xs[i], xs[j], length, signal);
            }
        }
        for (i, row) in matrix.iter_mut().enumerate() {
            row[i] += jitter; // keeps the matrix safely positive definite
        }
        let lower = cholesky(&matrix);
        let weights = solve_upper(&lower, &solve_lower(&lower, ys)); // K^-1 y
        Surrogate { xs: xs.to_vec(), length, signal, lower, weights }
    }

    /// The mean and the standard deviation of the value at x, given the evaluations.
    fn predict(&self, x: f64) -> (f64, f64) {
        let near: Vec<f64> = self.xs.iter().map(|&other| kernel(x, other, self.length, self.signal)).collect();
        let mut mean = 0.0;
        for i in 0..near.len() {
            mean += near[i] * self.weights[i];
        }
        let v = solve_lower(&self.lower, &near);
        let mut variance = self.signal * self.signal;
        for value in v {
            variance -= value * value;
        }
        (mean, square_root(variance))
    }
}

/// A number to two decimal places.
fn two_places(value: f64) -> String {
    let hundredths = if value >= 0.0 { (value * 100.0 + 0.5) as i64 } else { (-value * 100.0 + 0.5) as i64 };
    let sign = if value < 0.0 && hundredths > 0 { "-" } else { "" };
    format!("{sign}{}.{}{}", hundredths / 100, hundredths / 10 % 10, hundredths % 10)
}

/// The evaluations paid for so far, and the best of them.
struct Search<'a> {
    bumps: &'a [Bump],
    candidates: &'a [f64],
    t: &'a Tracer,
    chart: TracedPlot,
    tried: Vec<bool>,
    xs: Vec<f64>,
    ys: Vec<f64>,
    best_point: Option<usize>,
    best_x: f64,
    best_y: f64,
}

impl<'a> Search<'a> {
    fn new(bumps: &'a [Bump], candidates: &'a [f64], t: &'a Tracer) -> Search<'a> {
        Search {
            bumps,
            candidates,
            t,
            chart: t.plot("progress", &["best value found"], "evaluations", "value"),
            tried: vec![false; candidates.len()],
            xs: Vec::new(),
            ys: Vec::new(),
            best_point: None,
            best_x: 0.0,
            best_y: 0.0,
        }
    }

    fn count(&self) -> usize {
        self.xs.len()
    }

    /// Pay for one evaluation of the function, at candidate k.
    fn evaluate(&mut self, plane: &mut TracedPlane, k: usize) {
        let value = objective(self.bumps, self.candidates[k]);
        self.tried[k] = true;
        self.xs.push(self.candidates[k]);
        self.ys.push(value);
        let point = plane.add(self.candidates[k], value);
        plane.probe(point);
        plane.mark(point, "done");
        if self.best_point.is_none() || value > self.best_y {
            if let Some(best_point) = self.best_point {
                plane.mark(best_point, "done");
            }
            plane.mark(point, "target");
            self.best_point = Some(point);
            self.best_x = self.candidates[k];
            self.best_y = value;
        }
        self.t.set("evaluations", self.count());
        self.chart.add("best value found", self.count(), self.best_y);
    }
}

struct Found {
    x: f64,
    y: f64,
    evaluations: usize,
}

/// Evaluate the candidates in `start_at`, then choose each next one by the upper confidence bound, up to
/// `evaluations` in all. Candidates are `grid` evenly spaced values of x across the plane. Returns the best
/// x found, its value and the number of evaluations made.
fn optimize(
    bumps: &[Bump],
    start_at: &[usize],
    (grid, evaluations): (usize, usize),
    prior: Prior,
    exploration: f64,
    plane: &mut TracedPlane,
    t: &Tracer,
) -> Found {
    let mut candidates = Vec::new();
    let mut hidden: Line = Vec::new();
    for k in 0..grid {
        candidates.push(plane.x_min() + (plane.x_max() - plane.x_min()) * k as f64 / (grid - 1) as f64);
        hidden.push((candidates[k], objective(bumps, candidates[k])));
    }
    plane.path("hidden function", &hidden, false, "rejected");
    let mut search = Search::new(bumps, &candidates, t);
    for &k in start_at {
        search.evaluate(plane, k);
    }
    while search.count() < evaluations && search.count() < grid {
        let surrogate = Surrogate::new(&search.xs, &search.ys, prior);
        let mut mean_line: Line = Vec::new();
        let mut upper_line: Line = Vec::new();
        let mut lower_line: Line = Vec::new();
        let mut choice: Option<usize> = None;
        let mut choice_bound = 0.0;
        for k in 0..grid {
            let (mean, deviation) = surrogate.predict(candidates[k]);
            let bound = mean + exploration * deviation;
            mean_line.push((candidates[k], mean));
            upper_line.push((candidates[k], bound));
            lower_line.push((candidates[k], mean - exploration * deviation));
            if !search.tried[k] && (choice.is_none() || bound > choice_bound) {
                choice = Some(k);
                choice_bound = bound;
            }
        }
        plane.path("mean", &mean_line, false, "path");
        plane.path("upper bound", &upper_line, false, "visited");
        plane.path("lower bound", &lower_line, false, "visited");
        search.evaluate(plane, choice.unwrap());
    }
    Found { x: search.best_x, y: search.best_y, evaluations: search.count() }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Hidden function");
    t.legend("path", "Surrogate mean");
    t.legend("visited", "Mean plus and minus the weighted uncertainty");
    t.legend("done", "Evaluated");
    t.legend("target", "Best so far");
    let mut plane = t.plane("search", &input["plane"]);
    let bumps: Vec<Bump> = input["bumps"]
        .as_array()
        .iter()
        .map(|bump| Bump { centre: bump[0].as_f64(), width: bump[1].as_f64(), height: bump[2].as_f64() })
        .collect();
    let start_at: Vec<usize> = input["start_at"].as_array().iter().map(|k| k.as_usize()).collect();
    let grid = input["grid"].as_usize();
    let prior =
        Prior { length: input["length"].as_f64(), signal: input["signal"].as_f64(), jitter: input["jitter"].as_f64() };
    let found = optimize(
        &bumps,
        &start_at,
        (grid, input["evaluations"].as_usize()),
        prior,
        input["exploration"].as_f64(),
        &mut plane,
        t,
    );
    // For the note only: the true best candidate, by evaluating all of them, which the search cannot afford.
    let mut top_x = plane.x_min();
    let mut top_y = objective(&bumps, top_x);
    for k in 1..grid {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * k as f64 / (grid - 1) as f64;
        if objective(&bumps, x) > top_y {
            top_x = x;
            top_y = objective(&bumps, x);
        }
    }
    t.note(format!(
        "Best found in {} evaluations: f({}) = {}. The highest of all {grid} candidates is f({}) = {}",
        found.evaluations,
        two_places(found.x),
        two_places(found.y),
        two_places(top_x),
        two_places(top_y)
    ));
}
