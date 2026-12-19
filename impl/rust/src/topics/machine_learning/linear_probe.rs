//! Linear probe: train a logistic regression on a layer's activations to see what can be read from them with a straight cut.
//!
//! The network is small and fixed: its weights are the input. Random points are run through it, the activations
//! of each hidden layer are kept, and a probe (one weight per unit and a bias) is trained at each layer to
//! predict a property of the point. Accuracy is measured on points the probe never saw. The same probe is then
//! trained on shuffled labels: whatever it scores there, it scores by memorising.

use algoviz::prelude::*;

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;
type Labels = Vec<i64>; // 1 where the point has the property, 0 where it does not

const READABLE: i64 = 90; // held-out accuracy, in percent, from which a property counts as read by the probe

/// Fully connected layers: each hidden layer is a ReLU of weights · (the layer before) + biases, and the
/// output layer is the same sum without the ReLU.
struct Network {
    weights: Vec<Matrix>,
    biases: Matrix,
}

impl Network {
    fn new(layers: &Json) -> Network {
        let mut weights = Vec::new();
        let mut biases = Vec::new();
        for layer in layers.as_array() {
            let rows: Matrix = layer["weights"].as_array().iter().map(|row| row.as_f64_vec()).collect();
            weights.push(rows);
            biases.push(layer["biases"].as_f64_vec());
        }
        Network { weights, biases }
    }

    /// The values of every layer for one input point: the hidden layers in order, then the output.
    fn activations(&self, point: &[f64]) -> Matrix {
        let mut result = Vec::new();
        let mut values = point.to_vec();
        let last = self.weights.len() - 1;
        for k in 0..self.weights.len() {
            let mut layer = Vec::new();
            for j in 0..self.weights[k].len() {
                let mut total = self.biases[k][j];
                for i in 0..values.len() {
                    total += self.weights[k][j][i] * values[i];
                }
                layer.push(if k == last || total > 0.0 { total } else { 0.0 });
            }
            result.push(layer.clone());
            values = layer;
        }
        result
    }
}

/// The property the probe is asked to predict. Each is a fact about the input point alone.
fn has_property(kind: &str, point: &[f64]) -> bool {
    let x = point[0];
    let y = point[1];
    if kind == "same sign" {
        return x * y > 0.0;
    }
    if kind == "right half" {
        return x > 0.0;
    }
    if kind == "checkerboard" {
        // Squares half a unit wide, alternately in and out.
        let column = ((x + 1.0) * 2.0) as i64;
        let row = ((y + 1.0) * 2.0) as i64;
        return (column + row) % 2 == 0;
    }
    x + y > 0.0 // "upper right"
}

/// log(sigmoid(x)), arranged so that neither tail overflows.
fn log_sigmoid(x: f64) -> f64 {
    if x >= 0.0 {
        return -fmath::log(1.0 + fmath::exp(-x));
    }
    x - fmath::log(1.0 + fmath::exp(x))
}

/// Logistic regression: a weight for each unit of the layer, and a bias.
struct Probe {
    weights: Vector,
    bias: f64,
}

impl Probe {
    fn new(width: usize) -> Probe {
        Probe { weights: vec![0.0; width], bias: 0.0 }
    }

    fn score(&self, activation: &[f64]) -> f64 {
        let mut total = self.bias;
        for i in 0..self.weights.len() {
            total += self.weights[i] * activation[i];
        }
        total
    }

    fn predicts(&self, activation: &[f64]) -> bool {
        self.score(activation) > 0.0
    }

    /// The mean of -log(probability given to the true label).
    fn loss(&self, activations: &Matrix, labels: &Labels) -> f64 {
        let mut total = 0.0;
        for k in 0..labels.len() {
            let value = self.score(&activations[k]);
            total -= if labels[k] == 1 { log_sigmoid(value) } else { log_sigmoid(-value) };
        }
        total / labels.len() as f64
    }

    /// One step of gradient descent on the loss over all the training points.
    fn step(&mut self, activations: &Matrix, labels: &Labels, rate: f64) {
        let mut slope = vec![0.0; self.weights.len()];
        let mut bias_slope = 0.0;
        for k in 0..labels.len() {
            let error = fmath::sigmoid(self.score(&activations[k])) - (if labels[k] == 1 { 1.0 } else { 0.0 });
            for i in 0..slope.len() {
                slope[i] += error * activations[k][i];
            }
            bias_slope += error;
        }
        let count = labels.len() as f64;
        for i in 0..slope.len() {
            self.weights[i] -= rate * slope[i] / count;
        }
        self.bias -= rate * bias_slope / count;
    }

    fn accuracy(&self, activations: &Matrix, labels: &Labels) -> f64 {
        let mut right = 0;
        for k in 0..labels.len() {
            if self.predicts(&activations[k]) == (labels[k] == 1) {
                right += 1;
            }
        }
        right as f64 / labels.len() as f64
    }
}

/// Fit the probe, adding its loss to the chart every `every` epochs.
#[allow(clippy::too_many_arguments)]
fn train(
    probe: &mut Probe,
    activations: &Matrix,
    labels: &Labels,
    rate: f64,
    epochs: i64,
    every: i64,
    chart: &TracedPlot,
    name: &str,
) {
    chart.add(name, 0, probe.loss(activations, labels));
    for epoch in 1..=epochs {
        probe.step(activations, labels, rate);
        if epoch % every == 0 || epoch == epochs {
            chart.add(name, epoch, probe.loss(activations, labels));
        }
    }
}

/// A share as a whole percentage, rounded half away from zero.
fn percent(share: f64) -> i64 {
    let scaled = share * 100.0;
    if scaled >= 0.0 { (scaled + 0.5) as i64 } else { -((-scaled + 0.5) as i64) }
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

/// The cosine of the angle between two directions; 0 if either has no length.
fn cosine(a: &[f64], b: &[f64]) -> f64 {
    let mut dot = 0.0;
    let mut a_square = 0.0;
    let mut b_square = 0.0;
    for i in 0..a.len() {
        dot += a[i] * b[i];
        a_square += a[i] * a[i];
        b_square += b[i] * b[i];
    }
    let length = square_root(a_square) * square_root(b_square);
    if length > 0.0 { dot / length } else { 0.0 }
}

/// Points spread evenly over the square from -1 to 1.
fn make_points(prng: &mut Prng, count: i64) -> Matrix {
    let mut points = Vec::new();
    for _ in 0..count {
        let first = prng.next_double();
        let second = prng.next_double();
        points.push(vec![2.0 * first - 1.0, 2.0 * second - 1.0]);
    }
    points
}

/// The same labels dealt out to the points at random: the control task.
fn shuffled(labels: &Labels, prng: &mut Prng) -> Labels {
    let mut copy = labels.clone();
    prng.shuffle(&mut copy);
    copy
}

/// Mark the held-out points this probe gets wrong, and clear the marks of the probe before.
fn show_mistakes(probe: &Probe, activations: &Matrix, labels: &Labels, plane: &TracedPlane, dots: &[usize]) {
    let mut wrong = Vec::new();
    for (k, &dot) in dots.iter().enumerate() {
        if probe.predicts(&activations[k]) != (labels[k] == 1) {
            wrong.push(dot);
        }
    }
    plane.mark_all(dots, "idle");
    if !wrong.is_empty() {
        plane.mark_all(&wrong, "target");
    }
}

/// One layer's activations for every point.
fn layer_of(activations: &[Matrix], layer: usize) -> Matrix {
    activations.iter().map(|one| one[layer].clone()).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    let network = Network::new(&input["layers"]);
    let kind = input["property"].as_str().to_string();
    let mut prng = Prng::new(input["seed"].as_u64());
    let train_points = make_points(&mut prng, input["train"].as_i64());
    let test_points = make_points(&mut prng, input["held_out"].as_i64());
    let train_labels: Labels = train_points.iter().map(|p| if has_property(&kind, p) { 1 } else { 0 }).collect();
    let test_labels: Labels = test_points.iter().map(|p| if has_property(&kind, p) { 1 } else { 0 }).collect();
    let control_train = shuffled(&train_labels, &mut prng);
    let control_test = shuffled(&test_labels, &mut prng);
    let train_activations: Vec<Matrix> = train_points.iter().map(|p| network.activations(p)).collect();
    let test_activations: Vec<Matrix> = test_points.iter().map(|p| network.activations(p)).collect();
    t.legend("target", "Probe wrong");
    t.legend("done", "Read by the probe");

    let depth = network.weights.len();
    let mut sizes = vec![2];
    for layer_biases in &network.biases {
        sizes.push(layer_biases.len());
    }
    let outputs = input["outputs"].as_string_vec();
    let net = t.net("network", &sizes, &["x", "y"], &outputs);
    for k in 0..depth {
        net.set_weights(k + 1, &network.weights[k], &network.biases[k]);
    }
    net.activate(0, &test_points[0]);
    for k in 0..depth {
        net.activate(k + 1, &test_activations[0][k]);
    }
    let mut plane = t.plane("held-out points", &input["plane"]);
    let mut dots = Vec::new();
    for (k, point) in test_points.iter().enumerate() {
        dots.push(plane.add_with(point[0], point[1], None, if test_labels[k] == 1 { "diamond" } else { "dot" }));
    }
    t.set("property", kind.as_str());
    t.note(format!("Diamonds have the property '{kind}', dots do not; the probes never train on these points"));

    let probed: Vec<usize> = input["probed"].as_array().iter().map(|layer| layer.as_usize()).collect();
    let names: Vec<String> = probed.iter().map(|layer| format!("layer {layer}")).collect();
    let mut series = names.clone();
    for name in &names {
        series.push(format!("{name} shuffled"));
    }
    let chart = t.plot("probe loss", &series, "epoch", "loss on the training points");
    let mut table = t.table("accuracy", &names, &["train %", "held-out %", "shuffled train %", "shuffled held-out %"]);
    let rate = input["rate"].as_f64();
    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    let mut held_out = Vec::new();
    let mut memorised = Vec::new();
    let mut overlap = 0;
    let mut compared = false; // whether the last probe could be compared with the output weights
    for (row, &number) in probed.iter().enumerate() {
        let layer = number - 1;
        let inputs = layer_of(&train_activations, layer);
        let tests = layer_of(&test_activations, layer);

        let mut probe = Probe::new(inputs[0].len());
        train(&mut probe, &inputs, &train_labels, rate, epochs, every, &chart, &names[row]);
        table.set(row, 0, percent(probe.accuracy(&inputs, &train_labels)));
        let accuracy = percent(probe.accuracy(&tests, &test_labels));
        table.set(row, 1, accuracy);
        show_mistakes(&probe, &tests, &test_labels, &plane, &dots);
        held_out.push(accuracy);
        if accuracy >= READABLE {
            table.mark(row, 1, "done");
        }

        // The control: the same activations, the same number of each label, but no rule joining them.
        let mut control = Probe::new(inputs[0].len());
        train(&mut control, &inputs, &control_train, rate, epochs, every, &chart, &format!("{} shuffled", names[row]));
        let fitted = percent(control.accuracy(&inputs, &control_train));
        table.set(row, 2, fitted);
        table.set(row, 3, percent(control.accuracy(&tests, &control_test)));
        memorised.push(fitted);

        if layer + 1 == depth - 1 && network.weights[depth - 1].len() == 1 && accuracy >= READABLE {
            // The output is a weighted sum of this layer: does it read along the direction the probe found?
            overlap = percent(cosine(&probe.weights, &network.weights[depth - 1][0]));
            compared = true;
        }
    }

    let mut best = 0;
    let mut worst = held_out[0];
    for row in 0..probed.len() {
        if held_out[row] > held_out[best] {
            best = row;
        }
        if held_out[row] < worst {
            worst = held_out[row];
        }
    }
    if memorised[best] >= READABLE {
        t.note(format!(
            "The same probe fits {}% of shuffled labels on its training points: a high training accuracy proves nothing here",
            memorised[best]
        ));
    } else if held_out[best] < READABLE {
        t.note(format!(
            "No probe here reads '{kind}' ({}% held out at best): a probe finds only what is laid out along a line",
            held_out[best]
        ));
    } else if worst >= READABLE {
        t.note(format!("'{kind}' can be read with a straight cut at every layer probed"));
    } else {
        t.note(format!(
            "'{kind}' can be read with a straight cut at {} ({}%); the other probes fall short",
            names[best], held_out[best]
        ));
    }
    if compared {
        t.set("probe along output weights %", overlap);
        if -50 < overlap && overlap < 50 {
            t.note(format!(
                "The output's weights are almost at right angles to the probe's ({overlap}%): readable here, but the output does not read along this direction"
            ));
        } else {
            t.note(format!(
                "The output's weights run along the probe's direction ({overlap}%): the network computes its answer along it"
            ));
        }
    }
}
