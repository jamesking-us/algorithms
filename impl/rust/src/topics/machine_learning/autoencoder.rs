//! Autoencoder: a network trained to copy its input to its output through a narrow middle layer, so it must invent a short code.

use algoviz::prelude::*;

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;

/// An encoder from n inputs to a code of 2 sigmoid neurons and a decoder from the code back to n sigmoid outputs.
struct Autoencoder {
    encoder: Matrix, // encoder[j][i] connects input i to code neuron j
    encoder_biases: Vector,
    decoder: Matrix, // decoder[k][j] connects code neuron j to output k
    decoder_biases: Vector,
}

impl Autoencoder {
    fn new(size: usize, code: usize, prng: &mut Prng) -> Autoencoder {
        // Small random weights between -1 and 1: equal weights would stay equal for ever.
        let mut encoder = Vec::new();
        let mut encoder_biases = Vec::new();
        let mut decoder = Vec::new();
        let mut decoder_biases = Vec::new();
        for _ in 0..code {
            let row: Vector = (0..size).map(|_| prng.next_double() * 2.0 - 1.0).collect();
            encoder.push(row);
            encoder_biases.push(prng.next_double() * 2.0 - 1.0);
        }
        for _ in 0..size {
            let row: Vector = (0..code).map(|_| prng.next_double() * 2.0 - 1.0).collect();
            decoder.push(row);
            decoder_biases.push(prng.next_double() * 2.0 - 1.0);
        }
        Autoencoder { encoder, encoder_biases, decoder, decoder_biases }
    }

    /// The code: each middle neuron outputs the sigmoid of its weighted sum.
    fn encode(&self, pattern: &[f64]) -> Vector {
        let mut code = Vec::new();
        for j in 0..self.encoder.len() {
            let mut total = self.encoder_biases[j];
            for i in 0..pattern.len() {
                total += self.encoder[j][i] * pattern[i];
            }
            code.push(fmath::sigmoid(total));
        }
        code
    }

    /// The reconstruction: each output neuron's guess, between 0 and 1, that its bit is on.
    fn decode(&self, code: &[f64]) -> Vector {
        let mut output = Vec::new();
        for k in 0..self.decoder.len() {
            let mut total = self.decoder_biases[k];
            for j in 0..code.len() {
                total += self.decoder[k][j] * code[j];
            }
            output.push(fmath::sigmoid(total));
        }
        output
    }

    /// One step of gradient descent on one pattern: the pattern is both the input and the target.
    fn train(&mut self, pattern: &[f64], rate: f64, view: &TracedNet) {
        view.clear();
        view.activate(0, pattern);
        let code = self.encode(pattern);
        view.activate(1, &code);
        let output = self.decode(&code);
        view.activate(2, &output);

        // With sigmoid outputs and cross-entropy loss, each output's error is just output minus target.
        let output_errors: Vector = (0..pattern.len()).map(|k| output[k] - pattern[k]).collect();
        view.error(2, &output_errors);
        // Each code neuron is blamed by every output it feeds, scaled by the slope of its sigmoid.
        let mut code_errors = Vec::new();
        for j in 0..code.len() {
            let mut blame = 0.0;
            for k in 0..output.len() {
                blame += output_errors[k] * self.decoder[k][j];
            }
            code_errors.push(blame * code[j] * (1.0 - code[j]));
        }
        view.error(1, &code_errors);

        // Update: move every weight against its share of the error.
        for k in 0..output.len() {
            for j in 0..code.len() {
                self.decoder[k][j] -= rate * output_errors[k] * code[j];
            }
            self.decoder_biases[k] -= rate * output_errors[k];
        }
        for j in 0..code.len() {
            for i in 0..pattern.len() {
                self.encoder[j][i] -= rate * code_errors[j] * pattern[i];
            }
            self.encoder_biases[j] -= rate * code_errors[j];
        }
        view.set_weights(2, &self.decoder, &self.decoder_biases);
        view.set_weights(1, &self.encoder, &self.encoder_biases);
    }
}

/// Mean cross-entropy per bit between each pattern and its reconstruction.
fn loss(network: &Autoencoder, patterns: &Matrix) -> f64 {
    let mut total = 0.0;
    for pattern in patterns {
        let output = network.decode(&network.encode(pattern));
        for k in 0..pattern.len() {
            // Keep the logarithm finite when the network is certain.
            let guess = output[k].clamp(1e-12, 1.0 - 1e-12);
            if pattern[k] == 1.0 {
                total -= fmath::log(guess);
            } else {
                total -= fmath::log(1.0 - guess);
            }
        }
    }
    total / (patterns.len() * patterns[0].len()) as f64
}

/// Move each pattern's point to its code: where the two middle neurons put it.
fn show_codes(network: &Autoencoder, patterns: &Matrix, codes: &mut TracedPlane, points: &[usize]) {
    for p in 0..patterns.len() {
        let code = network.encode(&patterns[p]);
        codes.move_to(points[p], code[0], code[1]);
    }
}

fn bits_of(pattern: &[f64]) -> String {
    pattern.iter().map(|&bit| if bit == 1.0 { '1' } else { '0' }).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Reconstructed");
    t.legend("rejected", "Not reconstructed");
    let patterns: Matrix = input["patterns"].as_array().iter().map(|pattern| pattern.as_f64_vec()).collect();
    let size = patterns[0].len();
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut network = Autoencoder::new(size, 2, &mut prng);
    let bits: Vec<String> = (0..size).map(|i| format!("bit {}", i + 1)).collect();
    let view = t.net("network", &[size, 2, size], &bits, &bits);
    view.set_weights(1, &network.encoder, &network.encoder_biases);
    view.set_weights(2, &network.decoder, &network.decoder_biases);

    // The code space: one point per pattern, at the outputs of the two middle neurons.
    let mut codes = t.plane(
        "codes",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(1)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(1)),
            ("x_label", Json::from("code 1")),
            ("y_label", Json::from("code 2")),
        ]),
    );
    let mut points = Vec::new();
    for (p, pattern) in patterns.iter().enumerate() {
        let code = network.encode(pattern);
        let point = codes.add_with(code[0], code[1], bits_of(pattern).as_str(), "dot");
        codes.group(point, p);
        points.push(point);
    }
    let chart = t.plot("loss", &["loss"], "epoch", "cross-entropy per bit");
    chart.add("loss", 0, loss(&network, &patterns));

    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    let rate = input["rate"].as_f64();
    for epoch in 1..=epochs {
        for pattern in &patterns {
            network.train(pattern, rate, &view);
        }
        if epoch == 1 {
            t.note("Later epochs repeat exactly these steps. From here on only the codes, the weights and the loss are shown");
            view.clear();
            t.pause(); // training goes on, but its steps are no longer recorded
        }
        if epoch % every == 0 || epoch == epochs {
            t.resume();
            t.set("epoch", epoch);
            view.set_weights(1, &network.encoder, &network.encoder_biases);
            view.set_weights(2, &network.decoder, &network.decoder_biases);
            show_codes(&network, &patterns, &mut codes, &points);
            chart.add("loss", epoch, loss(&network, &patterns));
            t.pause();
        }
    }
    t.resume();

    // Push each pattern through the trained network: is every bit of the copy on the right side of 1/2?
    let names: Vec<String> = patterns.iter().map(|pattern| bits_of(pattern)).collect();
    let mut reconstruction = t.table("reconstruction", &names, &bits);
    for p in 0..patterns.len() {
        view.clear();
        view.activate(0, &patterns[p]);
        let code = network.encode(&patterns[p]);
        view.activate(1, &code);
        let output = network.decode(&code);
        view.activate(2, &output);
        let mut right = true;
        for k in 0..size {
            reconstruction.set_real(p, k, output[k]);
            if (output[k] >= 0.5) != (patterns[p][k] == 1.0) {
                right = false;
            }
        }
        codes.mark(points[p], if right { "done" } else { "rejected" });
    }
}
