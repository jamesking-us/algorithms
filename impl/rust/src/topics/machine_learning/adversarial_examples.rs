//! Adversarial examples: a small, well-aimed change to an input that flips a classifier's answer.
//!
//! A classifier is trained here on generated points (logistic regression, or a network with one hidden layer).
//! Then one correctly classified point is moved by the fast gradient sign method: every coordinate changes by
//! the same small amount, up or down according to the sign of the slope of the loss with respect to that
//! coordinate. Steps of growing size are tried until the answer flips, and random steps of that size are
//! tried for comparison.

use algoviz::prelude::*;

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;

struct Data {
    points: Matrix,
    labels: Vec<i64>,
}

/// The training points and their classes (0 or 1).
///
/// "blobs": the classes alternate; class 1 is centred at +shift in every coordinate and class 0 at -shift,
/// with Gaussian noise of the given spread. "ring": points spread evenly over a square; class 1 inside a circle.
fn make_data(prng: &mut Prng, spec: &Json, dim: usize) -> Data {
    let mut data = Data { points: Vec::new(), labels: Vec::new() };
    let count = spec["count"].as_i64();
    for k in 0..count {
        if spec["kind"].as_str() == "ring" {
            let radius = spec["radius"].as_f64();
            let first = prng.next_double();
            let second = prng.next_double();
            let x = 2.0 * first - 1.0;
            let y = 2.0 * second - 1.0;
            data.points.push(vec![x, y]);
            data.labels.push(if x * x + y * y < radius * radius { 1 } else { 0 });
        } else {
            let label = k % 2;
            let centre = if label == 1 { spec["shift"].as_f64() } else { -spec["shift"].as_f64() };
            let mut point = Vec::new();
            for _ in 0..dim {
                let bump = prng.next_gaussian();
                point.push(centre + spec["spread"].as_f64() * bump);
            }
            data.points.push(point);
            data.labels.push(label);
        }
    }
    data
}

/// log(sigmoid(x)), arranged so that neither tail overflows.
fn log_sigmoid(x: f64) -> f64 {
    if x >= 0.0 {
        return -fmath::log(1.0 + fmath::exp(-x));
    }
    x - fmath::log(1.0 + fmath::exp(x))
}

/// Logistic regression: score = w·x + b, and the probability of class 1 is sigmoid(score).
struct Logistic {
    weights: Vector,
    bias: f64,
}

impl Logistic {
    fn new(dim: usize) -> Logistic {
        Logistic { weights: vec![0.0; dim], bias: 0.0 }
    }

    fn score(&self, x: &[f64]) -> f64 {
        let mut total = self.bias;
        for i in 0..x.len() {
            total += self.weights[i] * x[i];
        }
        total
    }

    /// The slope of the loss with respect to each coordinate of the input: (p - label)·w.
    fn input_slope(&self, x: &[f64], label: i64) -> Vector {
        let error = fmath::sigmoid(self.score(x)) - label as f64;
        self.weights.iter().map(|&w| error * w).collect()
    }

    /// One step of gradient descent on the mean loss over all the points.
    fn step(&mut self, points: &Matrix, labels: &[i64], rate: f64) {
        let mut slope = vec![0.0; self.weights.len()];
        let mut bias_slope = 0.0;
        for k in 0..points.len() {
            let error = fmath::sigmoid(self.score(&points[k])) - labels[k] as f64;
            for i in 0..slope.len() {
                slope[i] += error * points[k][i];
            }
            bias_slope += error;
        }
        let count = points.len() as f64;
        for i in 0..slope.len() {
            self.weights[i] -= rate * slope[i] / count;
        }
        self.bias -= rate * bias_slope / count;
    }
}

/// One hidden layer of tanh units: score = v·tanh(W·x + c) + b.
struct Network {
    w: Matrix,
    c: Vector,
    v: Vector,
    bias: f64,
}

impl Network {
    fn new(dim: usize, hidden: usize, prng: &mut Prng) -> Network {
        let mut w = Vec::new();
        for _ in 0..hidden {
            let row: Vector = (0..dim).map(|_| prng.next_gaussian()).collect();
            w.push(row);
        }
        let mut v = Vec::new();
        for _ in 0..hidden {
            let draw = prng.next_gaussian();
            v.push(draw * 0.5);
        }
        Network { w, c: vec![0.0; hidden], v, bias: 0.0 }
    }

    fn hidden(&self, x: &[f64]) -> Vector {
        let mut values = Vec::new();
        for j in 0..self.c.len() {
            let mut total = self.c[j];
            for i in 0..x.len() {
                total += self.w[j][i] * x[i];
            }
            values.push(fmath::tanh(total));
        }
        values
    }

    fn score(&self, x: &[f64]) -> f64 {
        let h = self.hidden(x);
        let mut total = self.bias;
        for j in 0..h.len() {
            total += self.v[j] * h[j];
        }
        total
    }

    /// Backpropagation carried one step further than training needs: down to the input itself.
    fn input_slope(&self, x: &[f64], label: i64) -> Vector {
        let h = self.hidden(x);
        let mut total = self.bias;
        for j in 0..h.len() {
            total += self.v[j] * h[j];
        }
        let error = fmath::sigmoid(total) - label as f64;
        let mut slope = vec![0.0; x.len()];
        for j in 0..h.len() {
            let back = error * self.v[j] * (1.0 - h[j] * h[j]);
            for i in 0..x.len() {
                slope[i] += back * self.w[j][i];
            }
        }
        slope
    }

    /// One step of gradient descent on the mean loss over all the points.
    fn step(&mut self, points: &Matrix, labels: &[i64], rate: f64) {
        let units = self.c.len();
        let dim = points[0].len();
        let mut w_slope = vec![vec![0.0; dim]; units];
        let mut c_slope = vec![0.0; units];
        let mut v_slope = vec![0.0; units];
        let mut bias_slope = 0.0;
        for k in 0..points.len() {
            let h = self.hidden(&points[k]);
            let mut total = self.bias;
            for j in 0..units {
                total += self.v[j] * h[j];
            }
            let error = fmath::sigmoid(total) - labels[k] as f64;
            bias_slope += error;
            for j in 0..units {
                v_slope[j] += error * h[j];
                let back = error * self.v[j] * (1.0 - h[j] * h[j]);
                c_slope[j] += back;
                for i in 0..dim {
                    w_slope[j][i] += back * points[k][i];
                }
            }
        }
        let count = points.len() as f64;
        for j in 0..units {
            self.v[j] -= rate * v_slope[j] / count;
            self.c[j] -= rate * c_slope[j] / count;
            for i in 0..dim {
                self.w[j][i] -= rate * w_slope[j][i] / count;
            }
        }
        self.bias -= rate * bias_slope / count;
    }
}

/// What the attack needs from a classifier: a score (above 0 means class 1), the slope of the loss with
/// respect to the input, and a way to train it.
enum Model {
    Logistic(Logistic),
    Network(Network),
}

impl Model {
    fn score(&self, x: &[f64]) -> f64 {
        match self {
            Model::Logistic(m) => m.score(x),
            Model::Network(m) => m.score(x),
        }
    }

    fn input_slope(&self, x: &[f64], label: i64) -> Vector {
        match self {
            Model::Logistic(m) => m.input_slope(x, label),
            Model::Network(m) => m.input_slope(x, label),
        }
    }

    fn step(&mut self, points: &Matrix, labels: &[i64], rate: f64) {
        match self {
            Model::Logistic(m) => m.step(points, labels, rate),
            Model::Network(m) => m.step(points, labels, rate),
        }
    }
}

/// The mean of -log(probability given to the true class).
fn mean_loss(model: &Model, data: &Data) -> f64 {
    let mut total = 0.0;
    for k in 0..data.points.len() {
        let score = model.score(&data.points[k]);
        total -= if data.labels[k] == 1 { log_sigmoid(score) } else { log_sigmoid(-score) };
    }
    total / data.points.len() as f64
}

fn predicts(model: &Model, x: &[f64]) -> i64 {
    if model.score(x) > 0.0 { 1 } else { 0 }
}

/// The probability the model gives to the point's true class, as a whole percentage.
fn true_class_percent(model: &Model, x: &[f64], label: i64) -> i64 {
    let score = model.score(x);
    (fmath::sigmoid(if label == 1 { score } else { -score }) * 100.0 + 0.5) as i64
}

/// A correctly classified point: the one nearest the boundary, the surest one, or the one in the middle.
///
/// Points are ranked by how far their score is from 0, ties going to the earlier point. Returns None if the
/// model gets every point wrong.
fn pick_point(model: &Model, data: &Data, rule: &str) -> Option<usize> {
    let mut ranked: Vec<usize> =
        (0..data.points.len()).filter(|&k| predicts(model, &data.points[k]) == data.labels[k]).collect();
    for a in 1..ranked.len() {
        let mut b = a;
        while b > 0 && model.score(&data.points[ranked[b]]).abs() < model.score(&data.points[ranked[b - 1]]).abs() {
            ranked.swap(b, b - 1);
            b -= 1;
        }
    }
    if ranked.is_empty() {
        return None;
    }
    if rule == "nearest" {
        return Some(ranked[0]);
    }
    if rule == "surest" {
        return Some(ranked[ranked.len() - 1]);
    }
    Some(ranked[ranked.len() / 2])
}

fn sign(x: f64) -> f64 {
    if x > 0.0 {
        1.0
    } else if x < 0.0 {
        -1.0
    } else {
        0.0
    }
}

/// The point with every coordinate changed by `size` in its given direction (+1, -1 or 0).
fn moved(x: &[f64], directions: &[f64], size: f64) -> Vector {
    (0..x.len()).map(|i| x[i] + size * directions[i]).collect()
}

/// Up or down for each coordinate, by coin flip.
fn random_signs(prng: &mut Prng, dim: usize) -> Vector {
    (0..dim).map(|_| if prng.next_int(2) == 1 { 1.0 } else { -1.0 }).collect()
}

/// Where the line w·x + b = 0 crosses the edges of the picture: two points, unless it misses the picture.
fn boundary_line(model: &Logistic, plane: &TracedPlane) -> Vec<(f64, f64)> {
    let wx = model.weights[0];
    let wy = model.weights[1];
    let mut ends = Vec::new();
    if wy != 0.0 {
        for x in [plane.x_min(), plane.x_max()] {
            let y = -(model.bias + wx * x) / wy;
            if plane.y_min() <= y && y <= plane.y_max() {
                ends.push((x, y));
            }
        }
    }
    if wx != 0.0 {
        for y in [plane.y_min(), plane.y_max()] {
            let x = -(model.bias + wy * y) / wx;
            if plane.x_min() < x && x < plane.x_max() {
                ends.push((x, y));
            }
        }
    }
    ends.truncate(2);
    ends
}

/// A value in hundredths, rounded half away from zero, so that it can be drawn as a bar.
fn hundredths(x: f64) -> i64 {
    let scaled = x * 100.0;
    if scaled >= 0.0 { (scaled + 0.5) as i64 } else { -((-scaled + 0.5) as i64) }
}

fn all_hundredths(values: &[f64]) -> Vec<i64> {
    values.iter().map(|&value| hundredths(value)).collect()
}

fn attack_row(table: &mut TracedGrid, label: &str, size: f64, percent: i64, flipped: bool) {
    let row = table.add_labelled_row(label);
    table.set_real(row, 0, size);
    table.set(row, 1, percent);
    table.set_text(row, 2, if flipped { "yes" } else { "no" });
    if flipped {
        table.mark(row, 2, "target");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let dim = input["dim"].as_usize();
    let mut prng = Prng::new(input["seed"].as_u64());
    let data = make_data(&mut prng, &input["data"], dim);
    let is_network = input["model"].as_str() == "network";
    let mut model = if is_network {
        Model::Network(Network::new(dim, input["hidden"].as_usize(), &mut prng))
    } else {
        Model::Logistic(Logistic::new(dim))
    };
    t.legend("target", "Flipped");
    t.legend("pivot", "The point attacked");
    t.legend("done", "Gradient-sign step");
    t.legend("visited", "Random step");

    let flat = dim == 2; // two inputs can be drawn as a picture; more are drawn as bars
    let mut plane: Option<TracedPlane> = None;
    let mut dots = Vec::new();
    if flat {
        let p = plane.insert(t.plane("points", &input["plane"]));
        for k in 0..data.points.len() {
            dots.push(p.add_with(
                data.points[k][0],
                data.points[k][1],
                None,
                if data.labels[k] == 1 { "diamond" } else { "dot" },
            ));
        }
    }
    let chart = t.plot("loss", &["loss"], "epoch", "training loss");
    chart.add("loss", 0, mean_loss(&model, &data));
    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    let rate = input["rate"].as_f64();
    for epoch in 1..=epochs {
        model.step(&data.points, &data.labels, rate);
        if epoch % every == 0 || epoch == epochs {
            chart.add("loss", epoch, mean_loss(&model, &data));
        }
    }
    let mut right = 0;
    for k in 0..data.points.len() {
        if predicts(&model, &data.points[k]) == data.labels[k] {
            right += 1;
        }
    }
    t.set("training accuracy %", (right as f64 * 100.0 / data.points.len() as f64 + 0.5) as i64);
    if let Some(p) = plane.as_ref() {
        p.set_field(33, 33, |x, y| fmath::sigmoid(model.score(&[x, y])), false);
        if let Model::Logistic(logistic) = &model {
            let ends = boundary_line(logistic, p);
            if ends.len() == 2 {
                p.path("boundary", &ends, false, None);
            }
        }
    }

    let Some(target) = pick_point(&model, &data, input["pick"].as_str()) else {
        t.note("The classifier gets every point wrong: there is no correct answer to flip");
        return;
    };
    let x = data.points[target].clone();
    let label = data.labels[target];
    let slope = model.input_slope(&x, label);
    let directions: Vector = slope.iter().map(|&g| sign(g)).collect();
    let mut table = t.table("attack", NO_LABELS, &["step size", "true class %", "flipped"]);
    let before = true_class_percent(&model, &x, label);
    t.set("true class % before", before);
    let mut inputs: Option<TracedArray> = None;
    if let Some(p) = plane.as_ref() {
        p.mark(dots[target], "pivot");
        t.note(format!(
            "The point attacked is a class {label} point the classifier gives {before}% to; the loss rises fastest along the gradient's signs"
        ));
    } else {
        inputs = Some(t.array("input x 100", all_hundredths(&x)));
        t.note(format!(
            "A class {label} point with {dim} inputs, given {before}%; each bar is one input, in hundredths"
        ));
    }

    // Try steps of growing size along the signs of the gradient until the answer flips.
    let mut found = 0.0;
    let mut found_hundredths = 0; // the step size as a whole number of hundredths, for the notes
    let mut mark: Option<usize> = None;
    for entry in input["sizes"].as_array() {
        let step = entry.as_i64();
        let size = step as f64 / 100.0;
        let there = moved(&x, &directions, size);
        let flipped = predicts(&model, &there) != label;
        attack_row(&mut table, "sign step", size, true_class_percent(&model, &there, label), flipped);
        if let Some(p) = plane.as_mut() {
            match mark {
                None => {
                    mark = Some(p.add_with(there[0], there[1], "moved", if label == 1 { "diamond" } else { "dot" }))
                }
                Some(m) => p.move_to(m, there[0], there[1]),
            }
            p.path("sign step", &[(x[0], x[1]), (there[0], there[1])], false, "done");
        }
        if flipped {
            found = size;
            found_hundredths = step;
            if let (Some(p), Some(m)) = (plane.as_ref(), mark) {
                p.mark(m, "target");
            }
            break;
        }
    }
    if found_hundredths == 0 {
        t.note("None of these step sizes flips the answer: this point is too far from the boundary for them");
        return;
    }
    t.set("smallest step that flips", found);

    let mut walk: Option<TracedPlot> = None;
    if !flat {
        // Change the inputs one at a time and watch the score: every change pushes it the same way.
        let w =
            walk.insert(t.plot("score", &["sign step", "random step"], "inputs changed", "score (below 0 is class 0)"));
        let mut current = x.clone();
        w.add("sign step", 0, model.score(&current));
        let bars = inputs.as_mut().unwrap();
        for i in 0..dim {
            current[i] = x[i] + found * directions[i];
            bars.set(i, hundredths(current[i]));
            w.add("sign step", i + 1, model.score(&current));
        }
    }

    let tries = input["random"].as_i64();
    let mut flips = 0;
    for k in 0..tries {
        let signs = random_signs(&mut prng, dim);
        let there = moved(&x, &signs, found);
        let flipped = predicts(&model, &there) != label;
        if flipped {
            flips += 1;
        }
        if let Some(p) = plane.as_ref() {
            let name = format!("random {}", k + 1);
            attack_row(&mut table, &name, found, true_class_percent(&model, &there, label), flipped);
            p.path(&name, &[(x[0], x[1]), (there[0], there[1])], false, "visited");
        } else if k == 0 {
            let w = walk.as_ref().unwrap();
            let mut current = x.clone();
            w.add("random step", 0, model.score(&current));
            for i in 0..dim {
                current[i] = there[i];
                w.add("random step", i + 1, model.score(&current));
            }
        }
    }
    if tries > 0 {
        t.set("random steps tried", tries);
        t.set("random steps that flipped", flips);
    }
    if !flat && tries > 0 {
        t.note(format!(
            "Each input moved by {found_hundredths} hundredths; all {dim} changes push the score the same way and add up. Of {tries} random steps of the same size, {flips} flipped the answer"
        ));
    } else if !flat {
        t.note(format!(
            "Each input moved by {found_hundredths} hundredths; all {dim} changes push the score the same way and add up"
        ));
    } else if tries > 0 && flips == 0 {
        t.note(format!(
            "None of {tries} random steps of the same size flips the answer, though with only two coordinates about one in four would by chance"
        ));
    } else if tries > 0 {
        t.note(format!(
            "{} of {tries} random steps of the same size leave the answer alone; with only two coordinates, one random choice of signs in four is the gradient's own",
            tries - flips
        ));
    } else {
        t.note(format!(
            "A step of {found_hundredths} hundredths per coordinate is enough to carry the point across the boundary"
        ));
    }
}
