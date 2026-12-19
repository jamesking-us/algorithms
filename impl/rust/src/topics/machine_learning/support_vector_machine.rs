//! Support vector machine: the line between two classes with the widest margin, found by sequential minimal optimisation.

use algoviz::prelude::*;

const TOLERANCE: f64 = 0.001; // stop when no pair of points breaks the optimality conditions by more than this

type Line = Vec<(f64, f64)>;

/// Two points on the line w1·x + w2·y + b = level, on opposite edges of the plane. None if there is no line.
fn line(plane: &TracedPlane, w1: f64, w2: f64, b: f64, level: f64) -> Line {
    if w1 == 0.0 && w2 == 0.0 {
        return Vec::new();
    }
    if w2.abs() >= w1.abs() {
        // closer to horizontal: one end on the left edge, one on the right
        return vec![
            (plane.x_min(), (level - b - w1 * plane.x_min()) / w2),
            (plane.x_max(), (level - b - w1 * plane.x_max()) / w2),
        ];
    }
    vec![((level - b - w2 * plane.y_min()) / w1, plane.y_min()), ((level - b - w2 * plane.y_max()) / w1, plane.y_max())]
}

/// The maximal violating pair: i and j, and the b that each of them asks for.
struct Pair {
    i: Option<usize>,
    j: Option<usize>,
    high: f64,
    low: f64,
}

/// A linear support vector machine trained in its dual form.
///
/// Each point k has a class y_k of +1 or -1 and a multiplier alpha_k between 0 and C, and the
/// multipliers always balance: Σ alpha_k·y_k = 0. The line is w·p + b = 0 with
/// w = Σ alpha_k·y_k·p_k, so only points with alpha above zero, the support vectors, shape it.
struct Machine<'a> {
    plane: &'a mut TracedPlane,
    alphas: &'a mut TracedGrid,
    t: &'a Tracer,
    points: Vec<usize>,
    signs: Vec<i64>,
    c: f64,
    alpha: Vec<f64>,
    w1: f64,
    w2: f64,
    b: f64,
    markers: Vec<Option<usize>>, // the diamond over each support vector, or None
}

impl<'a> Machine<'a> {
    fn new(
        plane: &'a mut TracedPlane,
        alphas: &'a mut TracedGrid,
        t: &'a Tracer,
        points: Vec<usize>,
        signs: Vec<i64>,
        c: f64,
    ) -> Machine<'a> {
        let n = points.len();
        Machine {
            plane,
            alphas,
            t,
            points,
            signs,
            c,
            alpha: vec![0.0; n],
            w1: 0.0,
            w2: 0.0,
            b: 0.0,
            markers: vec![None; n],
        }
    }

    /// Improve the worst pair until no pair breaks the conditions by more than the tolerance. Whether that happened.
    fn train(&mut self, max_steps: i64) -> bool {
        for steps in 0..=max_steps {
            let worst = self.worst_pair();
            if worst.i.is_some() && worst.j.is_some() {
                self.b = (worst.high + worst.low) / 2.0; // b halfway between what the two sides ask for
            }
            if steps > 0 {
                self.show();
            }
            let (Some(i), Some(j)) = (worst.i, worst.j) else {
                return true;
            };
            if worst.high - worst.low < TOLERANCE {
                return true;
            }
            if steps == max_steps {
                return false;
            }
            self.t.set("violation", worst.high - worst.low);
            self.plane.pair(self.points[i], self.points[j]);
            self.step(i, j, worst.high, worst.low);
            self.mark_support(i);
            self.mark_support(j);
        }
        false
    }

    fn support_vectors(&self) -> i64 {
        self.alpha.iter().filter(|&&a| a > 0.0).count() as i64
    }

    /// Points on the wrong side of the line, or on it.
    fn training_errors(&self) -> i64 {
        let mut wrong = 0;
        for k in 0..self.points.len() {
            if self.signs[k] as f64 * self.score(k) <= 0.0 {
                wrong += 1;
            }
        }
        wrong
    }

    /// The kernel: here the plain dot product of two points.
    fn dot(&self, i: usize, j: usize) -> f64 {
        let (p, q) = (self.points[i], self.points[j]);
        self.plane.x(p) * self.plane.x(q) + self.plane.y(p) * self.plane.y(q)
    }

    /// The b that would put point k exactly on its own margin line: y_k - w·p_k.
    fn offset(&self, k: usize) -> f64 {
        self.signs[k] as f64 - (self.w1 * self.plane.x(self.points[k]) + self.w2 * self.plane.y(self.points[k]))
    }

    /// w·p + b for point k: positive on the +1 side of the line.
    fn score(&self, k: usize) -> f64 {
        self.w1 * self.plane.x(self.points[k]) + self.w2 * self.plane.y(self.points[k]) + self.b
    }

    /// Whether alpha_k·y_k may grow: alpha_k is below C for a +1 point, above 0 for a -1 point.
    fn can_raise(&self, k: usize) -> bool {
        if self.signs[k] > 0 { self.alpha[k] < self.c } else { self.alpha[k] > 0.0 }
    }

    /// Whether alpha_k·y_k may shrink.
    fn can_lower(&self, k: usize) -> bool {
        if self.signs[k] > 0 { self.alpha[k] > 0.0 } else { self.alpha[k] < self.c }
    }

    /// The maximal violating pair: of the points free to move, i asks for the largest b and j for the smallest.
    ///
    /// At the optimum no point that may be raised asks for more than any point that may be
    /// lowered, and b sits between the two. i or j is None if there is none.
    fn worst_pair(&self) -> Pair {
        let mut worst = Pair { i: None, j: None, high: 0.0, low: 0.0 };
        for k in 0..self.points.len() {
            let value = self.offset(k);
            if self.can_raise(k) && (worst.i.is_none() || value > worst.high) {
                worst.i = Some(k);
                worst.high = value;
            }
            if self.can_lower(k) && (worst.j.is_none() || value < worst.low) {
                worst.j = Some(k);
                worst.low = value;
            }
        }
        worst
    }

    /// Draw the line and the two margin lines, where the score is +1 and -1.
    fn show(&self) {
        let plane = &self.plane;
        plane.path("boundary", &line(plane, self.w1, self.w2, self.b, 0.0), false, "path");
        plane.path("margin +1", &line(plane, self.w1, self.w2, self.b, 1.0), false, None);
        plane.path("margin -1", &line(plane, self.w1, self.w2, self.b, -1.0), false, None);
    }

    /// Put a diamond over point k while it is a support vector, and take it away when it stops being one.
    fn mark_support(&mut self, k: usize) {
        if self.alpha[k] > 0.0 && self.markers[k].is_none() {
            let (x, y) = (self.plane.x(self.points[k]), self.plane.y(self.points[k]));
            let marker = self.plane.add_with(x, y, None, "diamond");
            self.markers[k] = Some(marker);
            self.plane.group(marker, (self.signs[k] + 1) / 2);
        } else if self.alpha[k] == 0.0
            && let Some(marker) = self.markers[k]
        {
            self.plane.remove(marker);
            self.markers[k] = None;
        }
    }

    /// Move alpha_i and alpha_j together, keeping Σ alpha·y = 0, as far as helps and the limits 0 and C allow.
    fn step(&mut self, i: usize, j: usize, high: f64, low: f64) {
        // Along this direction w changes by d·(p_i - p_j), and the objective is a parabola in d.
        let mut curvature = self.dot(i, i) + self.dot(j, j) - 2.0 * self.dot(i, j);
        if curvature <= 0.0 {
            curvature = 1e-12; // two points in the same place: the objective is a straight line, so go to a limit
        }
        let mut d = (high - low) / curvature;
        let room_i = if self.signs[i] > 0 { self.c - self.alpha[i] } else { self.alpha[i] };
        let room_j = if self.signs[j] > 0 { self.alpha[j] } else { self.c - self.alpha[j] };
        if room_i < d {
            d = room_i;
        }
        if room_j < d {
            d = room_j;
        }

        self.alpha[i] += self.signs[i] as f64 * d;
        self.alpha[j] -= self.signs[j] as f64 * d;
        if d == room_i {
            self.alpha[i] = if self.signs[i] > 0 { self.c } else { 0.0 }; // land exactly on the limit
        }
        if d == room_j {
            self.alpha[j] = if self.signs[j] > 0 { 0.0 } else { self.c };
        }
        self.alphas.set_real(0, i, self.alpha[i]);
        self.alphas.set_real(0, j, self.alpha[j]);
        let (p, q) = (self.points[i], self.points[j]);
        self.w1 += d * (self.plane.x(p) - self.plane.x(q));
        self.w2 += d * (self.plane.y(p) - self.plane.y(q));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    let mut signs = Vec::new();
    let mut columns = Vec::new();
    for item in input["points"].as_array() {
        let label = item[2].as_i64();
        let name = (points.len() + 1).to_string();
        let point = plane.add_with(item[0].as_f64(), item[1].as_f64(), name.as_str(), "dot");
        plane.group(point, label);
        points.push(point);
        signs.push(if label == 1 { 1 } else { -1 });
        columns.push(points.len().to_string());
    }
    let mut alphas = t.table("alpha", &["alpha"], &columns);
    t.set("C", &input["c"]);

    let max_steps = input["max_steps"].as_i64();
    let mut machine = Machine::new(&mut plane, &mut alphas, t, points, signs, input["c"].as_f64());
    if !machine.train(max_steps) {
        t.note(format!("Stopped at the limit of {max_steps} steps: some pair still breaks the conditions"));
    }
    t.set("violation", Json::Null);
    t.set("support vectors", machine.support_vectors());
    t.set("training errors", machine.training_errors());
}
