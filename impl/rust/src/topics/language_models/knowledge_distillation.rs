//! Knowledge distillation: a small student model learns from a teacher's whole probability table, not only from its top answer.
//!
//! The teacher is given: a table of scores, one per class, for every point. The student is softmax
//! regression. It is trained twice from the same start: once on hard labels (the teacher's top class
//! and nothing else) and once on the teacher's probabilities softened by a temperature.

use algoviz::prelude::*;

/// The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
const COLOURS: [&str; 3] = ["tree", "active", "done"];
// The columns of the results table.
const LOSS: usize = 0;
const WRONG: usize = 1;

type Weights = Vec<[f64; 3]>; // w_x, w_y, b for each class
type Point = (f64, f64);
type Polygon = Vec<Point>;
type Table = Vec<Vec<f64>>; // one row of numbers per point

/// The largest of the numbers; the first of several equal.
fn largest(values: &[f64]) -> f64 {
    let mut top = values[0];
    for &value in values {
        if value > top {
            top = value;
        }
    }
    top
}

/// The softmax of scores / temperature. A temperature above 1 moves probability from the top class to the others.
fn soften(scores: &[f64], temperature: f64) -> Vec<f64> {
    let top = largest(scores);
    let mut p = Vec::new();
    for &score in scores {
        p.push(fmath::exp((score - top) / temperature));
    }
    let mut total = 0.0;
    for &value in &p {
        total += value;
    }
    for value in p.iter_mut() {
        *value /= total;
    }
    p
}

/// The class with the highest score; the earliest of several equal.
fn top_class(scores: &[f64]) -> usize {
    let mut best = 0;
    for k in 1..scores.len() {
        if scores[k] > scores[best] {
            best = k;
        }
    }
    best
}

/// Each class's score w_x·x + w_y·y + b at a position.
fn student_scores(weights: &Weights, x: f64, y: f64) -> Vec<f64> {
    weights.iter().map(|w| w[0] * x + w[1] * y + w[2]).collect()
}

/// How far the student is from the teacher on these points: the average cross-entropy between
/// the teacher's probabilities and the student's, both at temperature 1.
fn distance(weights: &Weights, points: &[Point], teacher: &Table) -> f64 {
    let mut total = 0.0;
    for (i, &(x, y)) in points.iter().enumerate() {
        let z = student_scores(weights, x, y);
        let top = largest(&z);
        let mut spread = 0.0;
        for &score in &z {
            spread += fmath::exp(score - top);
        }
        let log_sum = top + fmath::log(spread);
        let q = soften(&teacher[i], 1.0);
        for k in 0..z.len() {
            total += q[k] * (log_sum - z[k]); // -q_k · log p_k, written so that it never asks for log(0)
        }
    }
    total / points.len() as f64
}

/// The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman).
fn clip(polygon: &Polygon, a: f64, b: f64, c: f64) -> Polygon {
    let mut kept = Vec::new();
    for k in 0..polygon.len() {
        let (px, py) = polygon[k];
        let (qx, qy) = polygon[(k + 1) % polygon.len()];
        let p_side = a * px + b * py + c;
        let q_side = a * qx + b * qy + c;
        if p_side >= 0.0 {
            kept.push((px, py));
        }
        if (p_side >= 0.0) != (q_side >= 0.0) {
            let share = p_side / (p_side - q_side);
            kept.push((px + share * (qx - px), py + share * (qy - py)));
        }
    }
    kept
}

/// Where class k scores at least as high as every other class: the plane cut by one line per rival.
fn region(plane: &TracedPlane, weights: &Weights, k: usize) -> Polygon {
    let mut polygon = vec![
        (plane.x_min(), plane.y_min()),
        (plane.x_max(), plane.y_min()),
        (plane.x_max(), plane.y_max()),
        (plane.x_min(), plane.y_max()),
    ];
    for j in 0..weights.len() {
        if j != k && !polygon.is_empty() {
            polygon = clip(
                &polygon,
                weights[k][0] - weights[j][0],
                weights[k][1] - weights[j][1],
                weights[k][2] - weights[j][2],
            );
        }
    }
    if polygon.len() >= 3 { polygon } else { Vec::new() }
}

/// What a training run needs besides its targets: the data and the step sizes.
struct Task {
    points: Vec<Point>,
    teacher: Table, // the teacher's scores for each training point
    held_out: Vec<Point>,
    held_out_teacher: Table,
    rate: f64,
    epochs: i64,
    every: i64,
}

/// Gradient descent from all-zero weights on the cross-entropy between `targets` and the student's
/// probabilities at `temperature`. Returns the weights, one row (w_x, w_y, b) per class.
fn train(
    name: &str,
    targets: &Table,
    temperature: f64,
    task: &Task,
    plane: &TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
) -> Weights {
    let n = task.points.len() as f64;
    let classes = targets[0].len();
    let mut weights: Weights = vec![[0.0, 0.0, 0.0]; classes];
    for epoch in 1..=task.epochs {
        chart.add(name, epoch - 1, distance(&weights, &task.held_out, &task.held_out_teacher));
        let mut slopes: Weights = vec![[0.0, 0.0, 0.0]; classes];
        for (i, &(x, y)) in task.points.iter().enumerate() {
            let p = soften(&student_scores(&weights, x, y), temperature);
            for k in 0..classes {
                // Softened scores have slopes 1/T as large; the customary factor T² keeps the step size comparable.
                let error = (p[k] - targets[i][k]) * temperature;
                slopes[k][0] += error * x;
                slopes[k][1] += error * y;
                slopes[k][2] += error;
            }
        }
        for k in 0..classes {
            for m in 0..3 {
                weights[k][m] -= task.rate * slopes[k][m] / n;
            }
        }
        if epoch % task.every == 0 || epoch == task.epochs {
            t.set("epoch", epoch);
            for k in 0..classes {
                plane.path(&format!("{}, class {}", name, k + 1), &region(plane, &weights, k), true, COLOURS[k]);
            }
        }
    }
    chart.add(name, task.epochs, distance(&weights, &task.held_out, &task.held_out_teacher));
    weights
}

/// Compare a trained student with the teacher on the held-out points. Returns the dots where their top classes differ.
fn judge(
    row: usize,
    weights: &Weights,
    task: &Task,
    dots: &[usize],
    plane: &TracedPlane,
    results: &mut TracedGrid,
) -> Vec<usize> {
    let mut wrong = Vec::new();
    for (i, &(x, y)) in task.held_out.iter().enumerate() {
        let z = student_scores(weights, x, y);
        if top_class(&z) != top_class(&task.held_out_teacher[i]) {
            wrong.push(dots[i]);
        }
    }
    if !wrong.is_empty() {
        plane.mark_all(&wrong, "rejected");
    }
    results.set_real(row, LOSS, distance(weights, &task.held_out, &task.held_out_teacher));
    results.set(row, WRONG, wrong.len());
    wrong
}

/// The teacher's scores for one point of the input.
fn scores_of(item: &Json) -> Vec<f64> {
    item[2].as_f64_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    let classes = input["train"][0][2].len();
    for (k, &colour) in COLOURS.iter().enumerate().take(classes) {
        t.legend(colour, &format!("Class {}", k + 1));
    }
    t.legend("rejected", "Disagrees with the teacher");
    t.legend("pivot", "Hard-label student");
    let temperature = input["temperature"].as_f64();
    let mut plane = t.plane("points", &input["plane"]);
    let mut task = Task {
        points: Vec::new(),
        teacher: Vec::new(),
        held_out: Vec::new(),
        held_out_teacher: Vec::new(),
        rate: 0.0,
        epochs: 0,
        every: 0,
    };
    for item in input["train"].as_array() {
        let scores = scores_of(item);
        let dot = plane.add(item[0].as_f64(), item[1].as_f64());
        plane.group(dot, top_class(&scores));
        task.points.push((item[0].as_f64(), item[1].as_f64()));
        task.teacher.push(scores);
    }
    let mut dots = Vec::new();
    for item in input["held_out"].as_array() {
        let scores = scores_of(item);
        let dot = plane.add_with(item[0].as_f64(), item[1].as_f64(), None, "diamond");
        plane.group(dot, top_class(&scores));
        task.held_out.push((item[0].as_f64(), item[1].as_f64()));
        task.held_out_teacher.push(scores);
        dots.push(dot);
    }
    let chart =
        t.plot("distance from the teacher", &["hard labels", "soft targets"], "epoch", "held-out cross-entropy");
    let mut results = t.table("results", &["hard labels", "soft targets"], &["held-out loss", "disagreements"]);
    task.rate = input["learning_rate"].as_f64();
    task.epochs = input["epochs"].as_i64();
    task.every = input["every"].as_i64();

    // Student 1: only the teacher's top class for each point, as a 1 among 0s.
    let mut hard: Table = Vec::new();
    for scores in &task.teacher {
        let mut target = vec![0.0; classes];
        target[top_class(scores)] = 1.0;
        hard.push(target);
    }
    t.set("temperature", 1);
    let weights = train("hard labels", &hard, 1.0, &task, &plane, &chart, t);
    let wrong = judge(0, &weights, &task, &dots, &plane, &mut results);
    for k in 0..classes {
        // this student's regions stay on screen, in one colour, to compare with the next
        plane.path(&format!("hard labels, class {}", k + 1), &region(&plane, &weights, k), true, "pivot");
    }

    // Student 2: the same model from the same start, on the teacher's probabilities at the temperature.
    t.note("The same student starts again from zero, now on the teacher's softened probabilities");
    if !wrong.is_empty() {
        plane.mark_all(&wrong, "idle");
    }
    let mut soft: Table = Vec::new();
    for scores in &task.teacher {
        soft.push(soften(scores, temperature));
    }
    t.set("temperature", temperature);
    let weights = train("soft targets", &soft, temperature, &task, &plane, &chart, t);
    judge(1, &weights, &task, &dots, &plane, &mut results);
}
