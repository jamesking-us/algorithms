//! Model merging and task vectors: combine two fine-tuned copies of one model by doing arithmetic on their weights.
//!
//! A small network with two outputs ("heads", one per task) is first trained on a general task: the base. One copy
//! is fine-tuned on task A, which trains head A and the shared hidden layer; another copy on task B. A task vector is
//! what fine-tuning added: fine-tuned weights minus base weights. Merging adds both task vectors to the base, scaled
//! by one number; scaling by one half is the plain average of the two copies. Without a shared base there are no task
//! vectors, and the plain average of two separately trained networks is tried instead.

use algoviz::prelude::*;

type Rules = Vec<String>;

struct Point {
    x: f64,
    y: f64,
}

/// The tasks: which points of the square from -1 to 1 are class 1.
fn label(rule: &str, x: f64, y: f64) -> i64 {
    let inside = match rule {
        "band" => -0.4 < x && x < 0.4,
        "stripe" => -0.4 < y && y < 0.4,
        "circle" => x * x + y * y < 0.45,
        "cross" => x * y > 0.0,
        _ => x > -0.2 && y > -0.2, // "corner"
    };
    if inside { 1 } else { 0 }
}

fn make_points(prng: &mut Prng, count: i64) -> Vec<Point> {
    let mut points = Vec::new();
    for _ in 0..count {
        let x = prng.next_double() * 2.0 - 1.0;
        let y = prng.next_double() * 2.0 - 1.0;
        points.push(Point { x, y });
    }
    points
}

/// Two inputs, `hidden` tanh neurons, two sigmoid outputs. All the weights are kept in one flat list, in order:
/// the hidden weights (from x, from y) for each neuron, the hidden biases, head 0's weights, head 1's weights, and
/// the two head biases. Merging is arithmetic on such lists.
#[derive(Clone)]
struct Model {
    hidden: usize,
    weights: Vec<f64>,
}

impl Model {
    /// Where the weight from hidden neuron j to a head is kept.
    fn head_weight(&self, head: usize, j: usize) -> usize {
        3 * self.hidden + head * self.hidden + j
    }

    fn head_bias(&self, head: usize) -> usize {
        5 * self.hidden + head
    }

    fn hidden_outputs(&self, x: f64, y: f64) -> Vec<f64> {
        let w = &self.weights;
        (0..self.hidden).map(|k| fmath::tanh(w[2 * self.hidden + k] + w[2 * k] * x + w[2 * k + 1] * y)).collect()
    }

    /// The probability a head gives to class 1.
    fn output(&self, head: usize, x: f64, y: f64) -> f64 {
        let values = self.hidden_outputs(x, y);
        let mut total = self.weights[self.head_bias(head)];
        for (j, &value) in values.iter().enumerate() {
            total += self.weights[self.head_weight(head, j)] * value;
        }
        fmath::sigmoid(total)
    }
}

/// Weights drawn evenly from -scale to scale, biases at zero.
fn random_model(hidden: usize, scale: f64, prng: &mut Prng) -> Model {
    let mut model = Model { hidden, weights: vec![0.0; 5 * hidden + 2] };
    for k in 0..2 * hidden {
        model.weights[k] = (prng.next_double() * 2.0 - 1.0) * scale;
    }
    for k in 3 * hidden..5 * hidden {
        model.weights[k] = (prng.next_double() * 2.0 - 1.0) * scale;
    }
    model
}

/// A copy trained by full-batch gradient descent on the cross-entropy of the heads listed. A head not listed is
/// not trained, but it still sees the hidden layer change under it.
fn trained(model: &Model, points: &[Point], rules: &Rules, heads: &[usize], epochs: i64, rate: f64) -> Model {
    let mut copy = model.clone();
    let h = copy.hidden;
    for _ in 0..epochs {
        let mut slopes = vec![0.0; copy.weights.len()];
        for p in points {
            let values = copy.hidden_outputs(p.x, p.y);
            let mut back = vec![0.0; h];
            for &head in heads {
                let w = &copy.weights;
                let mut total = w[copy.head_bias(head)];
                for j in 0..h {
                    total += w[copy.head_weight(head, j)] * values[j];
                }
                let error = fmath::sigmoid(total) - label(&rules[head], p.x, p.y) as f64;
                slopes[copy.head_bias(head)] += error;
                for j in 0..h {
                    slopes[copy.head_weight(head, j)] += error * values[j];
                    back[j] += error * w[copy.head_weight(head, j)];
                }
            }
            for k in 0..h {
                let signal = back[k] * (1.0 - values[k] * values[k]);
                slopes[2 * k] += signal * p.x;
                slopes[2 * k + 1] += signal * p.y;
                slopes[2 * h + k] += signal;
            }
        }
        for k in 0..copy.weights.len() {
            copy.weights[k] -= rate * slopes[k] / points.len() as f64;
        }
    }
    copy
}

fn accuracy(model: &Model, head: usize, rule: &str, points: &[Point]) -> i64 {
    let mut right = 0;
    for p in points {
        if (model.output(head, p.x, p.y) >= 0.5) == (label(rule, p.x, p.y) == 1) {
            right += 1;
        }
    }
    100 * right / points.len() as i64
}

/// base + scale · ((a - base) + (b - base)): both task vectors added to the base.
fn combined(base: &Model, a: &Model, b: &Model, scale: f64) -> Model {
    let weights = (0..base.weights.len())
        .map(|k| base.weights[k] + scale * ((a.weights[k] - base.weights[k]) + (b.weights[k] - base.weights[k])))
        .collect();
    Model { hidden: base.hidden, weights }
}

fn averaged(a: &Model, b: &Model) -> Model {
    let weights = (0..a.weights.len()).map(|k| (a.weights[k] + b.weights[k]) / 2.0).collect();
    Model { hidden: a.hidden, weights }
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

/// A non-negative number as text with two decimals, the same in every language.
fn two_places(x: f64) -> String {
    let hundredths = (x * 100.0 + 0.5) as i64;
    format!("{}.{}{}", hundredths / 100, hundredths / 10 % 10, hundredths % 10)
}

/// The cosine of the angle between the two task vectors: 0 when they change unrelated weights.
fn cosine(base: &Model, a: &Model, b: &Model) -> f64 {
    let mut dot = 0.0;
    let mut length_a = 0.0;
    let mut length_b = 0.0;
    for k in 0..base.weights.len() {
        let da = a.weights[k] - base.weights[k];
        let db = b.weights[k] - base.weights[k];
        dot += da * db;
        length_a += da * da;
        length_b += db * db;
    }
    if length_a == 0.0 || length_b == 0.0 {
        return 0.0;
    }
    dot / (square_root(length_a) * square_root(length_b))
}

/// The table of models and the two planes, each showing one head's output over the square.
struct Board<'a> {
    tasks: &'a Rules,
    test: &'a [Point],
    table: TracedGrid,
    planes: Vec<TracedPlane>,
}

impl<'a> Board<'a> {
    fn new(
        t: &Tracer,
        rows: &[&str],
        tasks: &'a Rules,
        training: &[Point],
        test: &'a [Point],
        spec: &Json,
    ) -> Board<'a> {
        let table = t.table("models", rows, &[format!("task A ({}) %", tasks[0]), format!("task B ({}) %", tasks[1])]);
        let mut planes = Vec::new();
        for (head, task) in tasks.iter().enumerate().take(2) {
            let name = format!("task {}: {}", if head == 0 { "A" } else { "B" }, task);
            let mut plane = t.plane(&name, spec);
            for p in training {
                let dot = plane.add(p.x, p.y);
                plane.group(dot, label(task, p.x, p.y));
            }
            planes.push(plane);
        }
        Board { tasks, test, table, planes }
    }

    /// Draw both heads' outputs and fill the model's row with its test accuracy on each task.
    fn show(&mut self, model: &Model, row: usize) -> Vec<i64> {
        let mut scores = Vec::new();
        for head in 0..2 {
            self.planes[head].set_field_scaled(21, 21, |x, y| model.output(head, x, y), false, 0.0, 1.0);
            let score = accuracy(model, head, &self.tasks[head], self.test);
            self.table.set(row, head, score);
            scores.push(score);
        }
        scores
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let training = make_points(&mut prng, input["train"].as_i64());
    let test = make_points(&mut prng, input["test"].as_i64());
    let hidden = input["hidden"].as_usize();
    let scale = input["scale"].as_f64();
    let rate = input["rate"].as_f64();
    let general: Rules = vec![input["pretrain"][0].as_str().to_string(), input["pretrain"][1].as_str().to_string()];
    let tasks: Rules = vec![input["tasks"][0].as_str().to_string(), input["tasks"][1].as_str().to_string()];
    let shared = input["shared_base"].as_bool();
    let pretrain_epochs = input["pretrain_epochs"].as_i64();
    let tune_epochs = input["tune_epochs"].as_i64();
    t.legend("done", "Merged model");
    t.legend("rejected", "Merge failed");

    if !shared {
        let mut board = Board::new(
            t,
            &["start 1, general", "start 2, general", "1 tuned on A", "2 tuned on B", "average"],
            &tasks,
            &training,
            &test,
            &input["plane"],
        );
        let first =
            trained(&random_model(hidden, scale, &mut prng), &training, &general, &[0, 1], pretrain_epochs, rate);
        board.show(&first, 0);
        let second =
            trained(&random_model(hidden, scale, &mut prng), &training, &general, &[0, 1], pretrain_epochs, rate);
        board.show(&second, 1);
        t.note(format!(
            "Two networks trained on the same general task ({} and {}) from different random starts",
            general[0], general[1]
        ));
        let tuned_a = trained(&first, &training, &tasks, &[0], tune_epochs, rate);
        let best_a = board.show(&tuned_a, 2)[0];
        let tuned_b = trained(&second, &training, &tasks, &[1], tune_epochs, rate);
        let best_b = board.show(&tuned_b, 3)[1];
        let merged = board.show(&averaged(&tuned_a, &tuned_b), 4);
        if merged[0] < best_a - 10 {
            board.table.mark(4, 0, "rejected");
        }
        if merged[1] < best_b - 10 {
            board.table.mark(4, 1, "rejected");
        }
        t.note(format!(
            "Averaging their weights gives {}% on task A and {}% on task B, against {best_a}% and {best_b}% for the two tuned networks: hidden neuron 3 of one network has nothing to do with neuron 3 of the other, so their average is neither",
            merged[0], merged[1]
        ));
        return;
    }

    let mut board = Board::new(
        t,
        &["base", "tuned on A", "tuned on B", "average", "task arithmetic"],
        &tasks,
        &training,
        &test,
        &input["plane"],
    );
    let base = trained(&random_model(hidden, scale, &mut prng), &training, &general, &[0, 1], pretrain_epochs, rate);
    board.show(&base, 0);
    t.note(format!(
        "The base: both heads trained on a general task ({} and {}) for {pretrain_epochs} epochs",
        general[0], general[1]
    ));
    let tuned_a = trained(&base, &training, &tasks, &[0], tune_epochs, rate);
    let best_a = board.show(&tuned_a, 1)[0];
    t.note(format!("A copy fine-tuned on task A only ({}): {best_a}% on it", tasks[0]));
    let tuned_b = trained(&base, &training, &tasks, &[1], tune_epochs, rate);
    let best_b = board.show(&tuned_b, 2)[1];
    t.note(format!("Another copy fine-tuned on task B only ({}): {best_b}% on it", tasks[1]));
    t.set("cosine of task vectors", cosine(&base, &tuned_a, &tuned_b));

    let chart = t.plot_with(
        "scaled task vectors",
        &["task A", "task B"],
        "scale",
        "test accuracy %",
        &PlotOptions { y_range: Some((0.0, 100.0)), ..Default::default() },
    );
    chart.reference("tuned on A", best_a);
    chart.reference("tuned on B", best_b);
    // The scale is chosen by accuracy on the training points; the test points are kept for judging the result.
    let mut chosen = 0.0;
    let mut chosen_fit = -1;
    for value in input["scales"].as_array() {
        let scaling = value.as_f64();
        let model = combined(&base, &tuned_a, &tuned_b, scaling);
        chart.add("task A", scaling, accuracy(&model, 0, &tasks[0], &test));
        chart.add("task B", scaling, accuracy(&model, 1, &tasks[1], &test));
        let fit = accuracy(&model, 0, &tasks[0], &training) + accuracy(&model, 1, &tasks[1], &training);
        if fit > chosen_fit {
            chosen_fit = fit;
            chosen = scaling;
        }
    }
    let average = board.show(&combined(&base, &tuned_a, &tuned_b, 0.5), 3);
    t.note(format!(
        "The average of the two copies is the base plus half of each task vector: {}% and {}%",
        average[0], average[1]
    ));
    t.set("chosen scale", chosen);
    let merged = board.show(&combined(&base, &tuned_a, &tuned_b, chosen), 4);
    let worst = (merged[0] - best_a).min(merged[1] - best_b);
    for head in 0..2 {
        board.table.mark(4, head, if worst >= -5 { "done" } else { "rejected" });
    }
    if worst >= -5 {
        t.note(format!(
            "Base + {} x (both task vectors), the scale picked on the training points: {}% and {}%, within 5 points of each fine-tuned copy on its own task, in one set of weights",
            two_places(chosen),
            merged[0],
            merged[1]
        ));
    } else {
        t.note(format!(
            "Base + {} x (both task vectors): {}% and {}%. Both tasks pull on the same hidden neurons, and the merge costs up to {} points against the fine-tuned copies",
            two_places(chosen),
            merged[0],
            merged[1],
            -worst
        ));
    }
}
