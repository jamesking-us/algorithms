//! A multilayer perceptron trained by backpropagation: forward pass, error, backward pass, update.

use algoviz::prelude::*;

struct Example {
    x: f64,
    y: f64,
    target: f64,
}

/// Two inputs, one hidden layer of tanh neurons and a single sigmoid output.
struct Network {
    hidden_weights: Vec<[f64; 2]>, // hidden_weights[j][i] connects input i to hidden neuron j
    hidden_biases: Vec<f64>,
    output_weights: Vec<f64>,
    output_bias: f64,
}

impl Network {
    fn new(hidden: usize, prng: &mut Prng) -> Network {
        // Start from random weights between -2 and 2: equal weights would stay equal for ever.
        let mut hidden_weights = Vec::new();
        let mut hidden_biases = Vec::new();
        for _ in 0..hidden {
            let first = prng.next_double() * 4.0 - 2.0;
            let second = prng.next_double() * 4.0 - 2.0;
            hidden_weights.push([first, second]);
            hidden_biases.push(prng.next_double() * 4.0 - 2.0);
        }
        let output_weights = (0..hidden).map(|_| prng.next_double() * 4.0 - 2.0).collect();
        let output_bias = prng.next_double() * 4.0 - 2.0;
        Network { hidden_weights, hidden_biases, output_weights, output_bias }
    }

    /// What each hidden neuron outputs for one input: tanh of its weighted sum.
    fn hidden_outputs(&self, x: f64, y: f64) -> Vec<f64> {
        (0..self.hidden_weights.len())
            .map(|j| fmath::tanh(self.hidden_biases[j] + self.hidden_weights[j][0] * x + self.hidden_weights[j][1] * y))
            .collect()
    }

    /// The network's answer, between 0 and 1: the sigmoid of the output neuron's weighted sum.
    fn output(&self, hidden: &[f64]) -> f64 {
        let mut total = self.output_bias;
        for (j, h) in hidden.iter().enumerate() {
            total += self.output_weights[j] * h;
        }
        fmath::sigmoid(total)
    }

    fn predict(&self, x: f64, y: f64) -> f64 {
        self.output(&self.hidden_outputs(x, y))
    }

    /// One step of gradient descent on one example.
    fn train(&mut self, x: f64, y: f64, target: f64, rate: f64, view: &TracedNet) {
        // Forward pass: compute the output, layer by layer.
        view.clear();
        view.activate(0, &[x, y]);
        let hidden = self.hidden_outputs(x, y);
        view.activate(1, &hidden);
        let out = self.output(&hidden);
        view.activate(2, &[out]);

        // Backward pass. With a sigmoid output and cross-entropy loss, the output's error is just this.
        let output_error = out - target;
        view.error(2, &[output_error]);
        // Each hidden neuron is blamed in proportion to its weight, scaled by the slope of tanh.
        let hidden_errors: Vec<f64> = (0..hidden.len())
            .map(|j| output_error * self.output_weights[j] * (1.0 - hidden[j] * hidden[j]))
            .collect();
        view.error(1, &hidden_errors);

        // Update: move every weight against its share of the error.
        for j in 0..hidden.len() {
            self.output_weights[j] -= rate * output_error * hidden[j];
        }
        self.output_bias -= rate * output_error;
        view.set_weights(2, &[&self.output_weights], &[self.output_bias]);
        for j in 0..hidden.len() {
            self.hidden_weights[j][0] -= rate * hidden_errors[j] * x;
            self.hidden_weights[j][1] -= rate * hidden_errors[j] * y;
            self.hidden_biases[j] -= rate * hidden_errors[j];
        }
        view.set_weights(1, &self.hidden_weights, &self.hidden_biases);
    }
}

/// Mean cross-entropy: small when confident and right, large when confident and wrong.
fn loss(network: &Network, examples: &[Example]) -> f64 {
    let mut total = 0.0;
    for example in examples {
        // Keep the logarithm finite when the network is certain.
        let output = network.predict(example.x, example.y).clamp(1e-12, 1.0 - 1e-12);
        if example.target == 1.0 {
            total -= fmath::log(output);
        } else {
            total -= fmath::log(1.0 - output);
        }
    }
    total / examples.len() as f64
}

/// What training shows as it goes.
struct Views {
    net: TracedNet,
    surface: TracedPlane,
    chart: TracedPlot,
}

/// Show where training has got to: the weights, the loss, and the output for every possible input.
fn report(network: &Network, examples: &[Example], epoch: i64, t: &Tracer, views: &Views) {
    t.set("epoch", epoch);
    views.net.set_weights(1, &network.hidden_weights, &network.hidden_biases);
    views.net.set_weights(2, &[&network.output_weights], &[network.output_bias]);
    views.surface.set_field(25, 25, |x, y| network.predict(x, y), false);
    views.chart.add("loss", epoch, loss(network, examples));
}

/// Train for a number of epochs. Every step of the first is shown, then a report every few epochs.
fn train(network: &mut Network, examples: &[Example], epochs: i64, rate: f64, every: i64, t: &Tracer, views: &Views) {
    report(network, examples, 0, t, views);
    for epoch in 1..=epochs {
        for example in examples {
            network.train(example.x, example.y, example.target, rate, &views.net);
        }
        if epoch == 1 {
            t.note("Later epochs repeat exactly these steps. From here on only the results are shown");
            views.net.clear();
            t.pause(); // training goes on, but its steps are no longer recorded
        }
        if epoch % every == 0 || epoch == epochs {
            t.resume();
            report(network, examples, epoch, t, views);
            t.pause();
        }
    }
    t.resume();
}

pub fn run(input: &Json, t: &Tracer) {
    let examples: Vec<Example> = input["examples"]
        .as_array()
        .iter()
        .map(|e| Example { x: e[0].as_f64(), y: e[1].as_f64(), target: e[2].as_f64() })
        .collect();
    let hidden = input["hidden"].as_usize();
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut network = Network::new(hidden, &mut prng);
    let net = t.net("network", &[2, hidden, 1], &["x", "y"], &["class"]);
    let mut surface = t.plane("output", &input["plane"]);
    let mut points = Vec::new();
    for example in &examples {
        let point = surface.add(example.x, example.y);
        surface.group(point, example.target as i64);
        points.push(point);
    }
    let chart = t.plot("loss", &["loss"], "epoch", "loss");
    let views = Views { net, surface, chart };
    train(
        &mut network,
        &examples,
        input["epochs"].as_i64(),
        input["rate"].as_f64(),
        input["every"].as_i64(),
        t,
        &views,
    );

    // Ask the trained network about each example in turn.
    for (k, example) in examples.iter().enumerate() {
        views.net.clear();
        views.net.activate(0, &[example.x, example.y]);
        let hidden_values = network.hidden_outputs(example.x, example.y);
        views.net.activate(1, &hidden_values);
        let output = network.output(&hidden_values);
        views.net.activate(2, &[output]);
        let right = (output >= 0.5) == (example.target == 1.0);
        views.surface.mark(points[k], if right { "done" } else { "rejected" });
    }
}
