//! Magnitude pruning and the lottery ticket: remove the smallest weights of a trained network, in rounds.
//!
//! A small network is trained on points of the plane. Each round removes the weights smallest in size until a
//! given share of all the weights is gone, measures the network as it is, then retrains what is left. The lottery
//! ticket check then takes the surviving connections (the mask) back to the start: once with the values they had
//! before any training ("rewound"), once with fresh random values, and trains each from there.

use std::cmp::Ordering;

use algoviz::prelude::*;

const PARTS: usize = 3; // weights per hidden neuron: from x, from y, and to the output

struct Point {
    x: f64,
    y: f64,
    target: f64,
}

/// The task: which points of the square from -1 to 1 are class 1.
fn label(rule: &str, x: f64, y: f64) -> i64 {
    if rule == "band" {
        return if -0.4 < x && x < 0.4 { 1 } else { 0 };
    }
    if rule == "circle" {
        return if x * x + y * y < 0.45 { 1 } else { 0 };
    }
    if x > -0.2 && y > -0.2 { 1 } else { 0 } // "corner"
}

/// `count` points drawn evenly over the square, each with its class.
fn make_points(prng: &mut Prng, count: i64, rule: &str) -> Vec<Point> {
    let mut points = Vec::new();
    for _ in 0..count {
        let x = prng.next_double() * 2.0 - 1.0;
        let y = prng.next_double() * 2.0 - 1.0;
        points.push(Point { x, y, target: label(rule, x, y) as f64 });
    }
    points
}

/// Two inputs, one hidden layer of tanh neurons, one sigmoid output.
///
/// Weight k belongs to hidden neuron k / 3: part 0 comes from x, part 1 from y, part 2 goes to the output.
/// Biases are never pruned.
#[derive(Clone)]
struct Network {
    hidden_weights: Vec<[f64; 2]>,
    hidden_biases: Vec<f64>,
    output_weights: Vec<f64>,
    output_bias: f64,
}

impl Network {
    fn size(&self) -> usize {
        PARTS * self.hidden_biases.len()
    }

    fn weight(&self, k: usize) -> f64 {
        let j = k / PARTS;
        if k % PARTS == 2 { self.output_weights[j] } else { self.hidden_weights[j][k % PARTS] }
    }

    fn set_weight(&mut self, k: usize, value: f64) {
        let j = k / PARTS;
        if k % PARTS == 2 {
            self.output_weights[j] = value;
        } else {
            self.hidden_weights[j][k % PARTS] = value;
        }
    }

    fn hidden_outputs(&self, x: f64, y: f64) -> Vec<f64> {
        (0..self.hidden_biases.len())
            .map(|j| fmath::tanh(self.hidden_biases[j] + self.hidden_weights[j][0] * x + self.hidden_weights[j][1] * y))
            .collect()
    }

    /// The probability the network gives to class 1.
    fn predict(&self, x: f64, y: f64) -> f64 {
        let hidden = self.hidden_outputs(x, y);
        let mut total = self.output_bias;
        for j in 0..hidden.len() {
            total += self.output_weights[j] * hidden[j];
        }
        fmath::sigmoid(total)
    }
}

/// Weights drawn evenly from -1 to 1, biases at zero.
fn random_network(hidden: usize, prng: &mut Prng) -> Network {
    let mut hidden_weights = Vec::new();
    for _ in 0..hidden {
        let from_x = prng.next_double() * 2.0 - 1.0;
        let from_y = prng.next_double() * 2.0 - 1.0;
        hidden_weights.push([from_x, from_y]);
    }
    let output_weights = (0..hidden).map(|_| prng.next_double() * 2.0 - 1.0).collect();
    Network { hidden_weights, hidden_biases: vec![0.0; hidden], output_weights, output_bias: 0.0 }
}

/// Full-batch gradient descent on the mean cross-entropy. A removed weight stays at zero: it is never updated.
fn train(network: &mut Network, alive: &[bool], points: &[Point], epochs: i64, rate: f64) {
    let hidden = network.hidden_biases.len();
    for _ in 0..epochs {
        let mut slopes = vec![0.0; network.size()];
        let mut bias_slopes = vec![0.0; hidden];
        let mut output_bias_slope = 0.0;
        for p in points {
            let values = network.hidden_outputs(p.x, p.y);
            let mut total = network.output_bias;
            for j in 0..hidden {
                total += network.output_weights[j] * values[j];
            }
            let error = fmath::sigmoid(total) - p.target;
            output_bias_slope += error;
            for j in 0..hidden {
                slopes[PARTS * j + 2] += error * values[j];
                let back = error * network.output_weights[j] * (1.0 - values[j] * values[j]);
                slopes[PARTS * j] += back * p.x;
                slopes[PARTS * j + 1] += back * p.y;
                bias_slopes[j] += back;
            }
        }
        let count = points.len() as f64;
        for k in 0..network.size() {
            if alive[k] {
                network.set_weight(k, network.weight(k) - rate * slopes[k] / count);
            }
        }
        for j in 0..hidden {
            network.hidden_biases[j] -= rate * bias_slopes[j] / count;
        }
        network.output_bias -= rate * output_bias_slope / count;
    }
}

/// The percentage of points the network puts in the right class.
fn accuracy(network: &Network, points: &[Point]) -> i64 {
    let mut right = 0;
    for p in points {
        if (network.predict(p.x, p.y) >= 0.5) == (p.target == 1.0) {
            right += 1;
        }
    }
    100 * right / points.len() as i64
}

/// Remove the smallest surviving weights (by size; the lower number first on a tie) until `keep` are left.
fn prune(network: &mut Network, alive: &mut [bool], keep: usize) -> i64 {
    let mut survivors: Vec<usize> = (0..network.size()).filter(|&k| alive[k]).collect();
    survivors.sort_by(|&a, &b| {
        let size_a = network.weight(a).abs();
        let size_b = network.weight(b).abs();
        if size_a < size_b || (size_a == size_b && a < b) {
            Ordering::Less
        } else if size_b < size_a || (size_a == size_b && b < a) {
            Ordering::Greater
        } else {
            Ordering::Equal
        }
    });
    let mut removed = 0;
    for &k in survivors.iter().take(survivors.len().saturating_sub(keep)) {
        alive[k] = false;
        network.set_weight(k, 0.0);
        removed += 1;
    }
    removed
}

/// A copy of the network with the removed weights set to zero.
fn masked(network: &Network, alive: &[bool]) -> Network {
    let mut copy = network.clone();
    for k in 0..copy.size() {
        if !alive[k] {
            copy.set_weight(k, 0.0);
        }
    }
    copy
}

/// Draw the weights (a removed one is a faint zero) and the network's output over the plane.
fn show(network: &Network, view: &TracedNet, plane: &TracedPlane) {
    view.set_weights(1, &network.hidden_weights, &network.hidden_biases);
    view.set_weights(2, &[&network.output_weights], &[network.output_bias]);
    plane.set_field_scaled(21, 21, |x, y| network.predict(x, y), false, 0.0, 1.0);
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let rule = input["rule"].as_str();
    let training = make_points(&mut prng, input["train"].as_i64(), rule);
    let test = make_points(&mut prng, input["test"].as_i64(), rule);
    let hidden = input["hidden"].as_usize();
    let epochs = input["epochs"].as_i64();
    let rate = input["rate"].as_f64();
    let mut network = random_network(hidden, &mut prng);
    let start = network.clone(); // the values every weight had before training, kept for rewinding
    let mut alive = vec![true; network.size()];
    let total = network.size() as i64;

    t.legend("done", "Rewound beats a fresh start");
    t.legend("rejected", "No better than the commoner class");
    let view = t.net("network", &[2, hidden, 1], &["x", "y"], &["class 1"]);
    let mut plane = t.plane("output", &input["plane"]);
    for p in &training {
        let dot = plane.add(p.x, p.y);
        plane.group(dot, p.target as i64);
    }
    let rounds = input["rounds"].as_i64_vec();
    let mut rows = vec!["dense".to_string()];
    for share in &rounds {
        rows.push(format!("{share}% removed"));
    }
    let mut table = t.table("rounds", &rows, &["weights", "pruned", "retrained", "rewound", "fresh start"]);
    let chart = t.plot_with(
        "test accuracy",
        &["pruned", "retrained", "rewound", "fresh start"],
        "% of weights removed",
        "test accuracy %",
        &PlotOptions { y_range: Some((0.0, 100.0)), ..Default::default() },
    );
    let mut ones = 0;
    for p in &test {
        if p.target == 1.0 {
            ones += 1;
        }
    }
    let test_count = test.len() as i64;
    let majority = 100 * ones.max(test_count - ones) / test_count;
    chart.reference("always the commoner class", majority);

    train(&mut network, &alive, &training, epochs, rate);
    let dense = accuracy(&network, &test);
    show(&network, &view, &plane);
    table.set(0, 0, total);
    table.set(0, 1, dense);
    chart.reference("dense", dense);
    t.note(format!(
        "The dense network after {epochs} epochs: {total} weights, {dense}% right on {test_count} test points"
    ));

    let mut best_gap = 0;
    let mut best_round = 0;
    let mut keep = total;
    for (r, &share) in rounds.iter().enumerate() {
        let row = r + 1;
        keep = total - (total * share + 50) / 100;
        let removed = prune(&mut network, &mut alive, keep as usize);
        t.set("weights left", keep);
        show(&network, &view, &plane);
        let pruned = accuracy(&network, &test);
        table.set(row, 0, keep);
        table.set(row, 1, pruned);
        chart.add("pruned", share, pruned);
        t.note(format!(
            "Remove the {removed} smallest weights: {keep} of {total} are left, and without retraining {pruned}% are right"
        ));

        train(&mut network, &alive, &training, input["retrain"].as_i64(), rate);
        show(&network, &view, &plane);
        let retrained = accuracy(&network, &test);
        table.set(row, 2, retrained);
        chart.add("retrained", share, retrained);

        // The lottery ticket check: the same mask, trained from the start.
        let mut ticket = masked(&start, &alive);
        view.set_weights(1, &ticket.hidden_weights, &ticket.hidden_biases);
        view.set_weights(2, &[&ticket.output_weights], &[ticket.output_bias]);
        train(&mut ticket, &alive, &training, epochs, rate);
        show(&ticket, &view, &plane);
        let rewound = accuracy(&ticket, &test);
        table.set(row, 3, rewound);
        chart.add("rewound", share, rewound);

        let mut fresh = masked(&random_network(hidden, &mut prng), &alive);
        view.set_weights(1, &fresh.hidden_weights, &fresh.hidden_biases);
        view.set_weights(2, &[&fresh.output_weights], &[fresh.output_bias]);
        train(&mut fresh, &alive, &training, epochs, rate);
        show(&fresh, &view, &plane);
        let restarted = accuracy(&fresh, &test);
        table.set(row, 4, restarted);
        chart.add("fresh start", share, restarted);
        if rewound - restarted > best_gap {
            best_gap = rewound - restarted;
            best_round = row;
        }
        t.note(format!(
            "Retrained, the pruned network gets {retrained}%. The same {keep} connections trained from the start: {rewound}% with their original starting values, {restarted}% with fresh ones"
        ));
        show(&network, &view, &plane);
    }

    if best_gap >= 5 {
        table.mark(best_round, 3, "done");
        t.note(format!(
            "At {} the rewound ticket beats a fresh start by {best_gap} points: here the starting values matter, not only which connections survive",
            rows[best_round]
        ));
    } else {
        t.note(
            "Fresh starting values do as well as the rewound ones here: on this task the mask alone carries what was \
             learnt",
        );
    }
    let last = rounds.len();
    if table.value(last, 2) <= majority + 2 {
        table.mark(last, 2, "rejected");
        t.note(format!(
            "With {keep} weights left even retraining does no better than always answering the commoner class ({majority}%): too much was removed"
        ));
    }
}
