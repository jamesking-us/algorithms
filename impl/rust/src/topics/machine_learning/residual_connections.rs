//! Residual connections and normalisation: what lets a deep, narrow network train at all.
//!
//! One network, three wirings, the same starting weights. Plain: each layer replaces the signal,
//! h = ReLU(W·h + b). Residual: each layer adds to it, h = h + ReLU(W·h + b). Residual with normalisation:
//! the layer reads the signal rescaled to size 1, h = h + ReLU(W·(h / rms(h)) + b). Gradient descent with
//! momentum fits a curve; the bars show how much of the error signal reaches each layer on the way back.

use algoviz::prelude::*;

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;

const LIMIT: f64 = 10000.0; // a loss above this (or not a number) means training has blown up
const FITTED: f64 = 0.02; // a loss below this counts as having fitted the curve
const STARVED: i64 = 5; // a first layer whose bar is this low (percent of the largest) gets next to no error signal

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

/// What one forward pass leaves behind: the signal after each layer, and each layer's input and output.
#[derive(Default)]
struct Pass {
    streams: Matrix,  // streams[k] is the signal entering layer k; the last one feeds the output
    sizes: Vector,    // the size each layer divided its input by (1 unless normalising)
    reads: Matrix,    // what each layer read
    branches: Matrix, // what each layer computed
    output: f64,
}

/// One number in, `depth` layers of `width` units, one number out.
struct DeepNetwork {
    depth: usize,
    width: usize,
    wiring: String,
    w_in: Vector,
    b_in: Vector,
    weights: Vec<Matrix>,
    biases: Matrix,
    w_out: Vector,
    b_out: f64,
    // One velocity per parameter, for momentum.
    v_w_in: Vector,
    v_b_in: Vector,
    v_weights: Vec<Matrix>,
    v_biases: Matrix,
    v_w_out: Vector,
    v_b_out: f64,
}

impl DeepNetwork {
    fn new(depth: usize, width: usize, wiring: String, prng: &mut Prng, scale: f64) -> DeepNetwork {
        let w_in: Vector = (0..width).map(|_| prng.next_gaussian()).collect();
        let mut weights = Vec::new();
        for _ in 0..depth {
            let mut rows = Vec::new();
            for _ in 0..width {
                let mut row = Vec::new();
                for _ in 0..width {
                    let draw = prng.next_gaussian();
                    row.push(draw * scale);
                }
                rows.push(row);
            }
            weights.push(rows);
        }
        let mut w_out = Vec::new();
        for _ in 0..width {
            let draw = prng.next_gaussian();
            w_out.push(draw * 0.5);
        }
        DeepNetwork {
            depth,
            width,
            wiring,
            w_in,
            b_in: vec![0.0; width],
            weights,
            biases: vec![vec![0.0; width]; depth],
            w_out,
            b_out: 0.0,
            v_w_in: vec![0.0; width],
            v_b_in: vec![0.0; width],
            v_weights: vec![vec![vec![0.0; width]; width]; depth],
            v_biases: vec![vec![0.0; width]; depth],
            v_w_out: vec![0.0; width],
            v_b_out: 0.0,
        }
    }

    /// Run one input through the network, keeping what the backward pass will need.
    fn forward(&self, x: f64) -> Pass {
        let mut run = Pass::default();
        let width = self.width;
        let mut h: Vector = (0..width).map(|i| self.w_in[i] * x + self.b_in[i]).collect();
        run.streams.push(h.clone());
        for layer in 0..self.depth {
            let mut size = 1.0;
            let mut read = h.clone();
            if self.wiring == "residual+norm" {
                let mut total = 0.0;
                for &value in &h {
                    total += value * value;
                }
                size = square_root(total / width as f64 + 1e-6);
                for i in 0..width {
                    read[i] = h[i] / size;
                }
            }
            let mut branch = Vec::new();
            for j in 0..width {
                let mut total = self.biases[layer][j];
                for i in 0..width {
                    total += self.weights[layer][j][i] * read[i];
                }
                branch.push(if total > 0.0 { total } else { 0.0 });
            }
            run.sizes.push(size);
            run.reads.push(read);
            if self.wiring == "plain" {
                h = branch.clone();
            } else {
                for i in 0..width {
                    h[i] += branch[i];
                }
            }
            run.branches.push(branch);
            run.streams.push(h.clone());
        }
        let mut total = self.b_out;
        for i in 0..width {
            total += self.w_out[i] * h[i];
        }
        run.output = total;
        run
    }

    fn predict(&self, x: f64) -> f64 {
        self.forward(x).output
    }
}

/// The slope of the loss for every parameter, summed over the examples, and the error signal per layer.
struct Slopes {
    w_in: Vector,
    b_in: Vector,
    weights: Vec<Matrix>,
    biases: Matrix,
    w_out: Vector,
    b_out: f64,
    signal: Vector, // the mean size of the error arriving at each layer's units
    loss: f64,
}

impl Slopes {
    fn new(depth: usize, width: usize) -> Slopes {
        Slopes {
            w_in: vec![0.0; width],
            b_in: vec![0.0; width],
            weights: vec![vec![vec![0.0; width]; width]; depth],
            biases: vec![vec![0.0; width]; depth],
            w_out: vec![0.0; width],
            b_out: 0.0,
            signal: vec![0.0; depth],
            loss: 0.0,
        }
    }
}

/// Backpropagation over all the examples: the mean squared error and its slope for every parameter.
fn backward(net: &DeepNetwork, xs: &[f64], ys: &[f64]) -> Slopes {
    let mut slopes = Slopes::new(net.depth, net.width);
    let count = xs.len() as f64;
    let width = net.width;
    let units = width as f64;
    for k in 0..xs.len() {
        let run = net.forward(xs[k]);
        let error = run.output - ys[k];
        slopes.loss += error * error / count;
        let d_out = 2.0 * error / count;
        slopes.b_out += d_out;
        let last = &run.streams[net.depth];
        let mut d_stream = Vec::new(); // the slope of the loss for the signal leaving the current layer
        for i in 0..width {
            slopes.w_out[i] += d_out * last[i];
            d_stream.push(d_out * net.w_out[i]);
        }
        for layer in (0..net.depth).rev() {
            // Through the ReLU: a unit that is switched off passes nothing back.
            let d_branch: Vector =
                (0..width).map(|j| if run.branches[layer][j] > 0.0 { d_stream[j] } else { 0.0 }).collect();
            let mut d_read = vec![0.0; width];
            for j in 0..width {
                slopes.signal[layer] += d_branch[j].abs() / units;
                slopes.biases[layer][j] += d_branch[j];
                for i in 0..width {
                    slopes.weights[layer][j][i] += d_branch[j] * run.reads[layer][i];
                    d_read[i] += d_branch[j] * net.weights[layer][j][i];
                }
            }
            if net.wiring == "residual+norm" {
                // Through h / rms(h): the part of the slope along h itself is removed.
                let h = &run.streams[layer];
                let size = run.sizes[layer];
                let mut along = 0.0;
                for i in 0..width {
                    along += d_read[i] * h[i];
                }
                for i in 0..width {
                    d_read[i] = d_read[i] / size - h[i] * along / (units * size * size * size);
                }
            }
            if net.wiring == "plain" {
                d_stream = d_read;
            } else {
                // The skip connection: the slope passes straight through, and the layer's own share is added.
                for i in 0..width {
                    d_stream[i] += d_read[i];
                }
            }
        }
        for i in 0..width {
            slopes.w_in[i] += d_stream[i] * xs[k];
            slopes.b_in[i] += d_stream[i];
        }
    }
    slopes
}

/// One step of gradient descent with momentum on every parameter.
fn update(net: &mut DeepNetwork, slopes: &Slopes, rate: f64, momentum: f64) {
    let width = net.width;
    for i in 0..width {
        net.v_w_in[i] = momentum * net.v_w_in[i] - rate * slopes.w_in[i];
        net.w_in[i] += net.v_w_in[i];
        net.v_b_in[i] = momentum * net.v_b_in[i] - rate * slopes.b_in[i];
        net.b_in[i] += net.v_b_in[i];
        net.v_w_out[i] = momentum * net.v_w_out[i] - rate * slopes.w_out[i];
        net.w_out[i] += net.v_w_out[i];
    }
    net.v_b_out = momentum * net.v_b_out - rate * slopes.b_out;
    net.b_out += net.v_b_out;
    for layer in 0..net.depth {
        for j in 0..width {
            net.v_biases[layer][j] = momentum * net.v_biases[layer][j] - rate * slopes.biases[layer][j];
            net.biases[layer][j] += net.v_biases[layer][j];
            for i in 0..width {
                net.v_weights[layer][j][i] = momentum * net.v_weights[layer][j][i] - rate * slopes.weights[layer][j][i];
                net.weights[layer][j][i] += net.v_weights[layer][j][i];
            }
        }
    }
}

/// The mean size of the signal leaving the last layer, as a percentage of its size entering the first.
fn forward_growth(net: &DeepNetwork, xs: &[f64]) -> i64 {
    let mut first = 0.0;
    let mut last = 0.0;
    for &x in xs {
        let run = net.forward(x);
        for i in 0..net.width {
            first += run.streams[0][i].abs();
            last += run.streams[net.depth][i].abs();
        }
    }
    if first == 0.0 {
        return 0;
    }
    (last / first * 100.0 + 0.5) as i64
}

/// Each layer's error signal as a percentage of the largest; only the bars that change are rewritten.
fn show_signal(signal: &[f64], bars: &mut TracedArray) {
    let mut largest = 0.0;
    for &value in signal {
        if value > largest {
            largest = value;
        }
    }
    for (layer, &value) in signal.iter().enumerate() {
        let share = if largest > 0.0 { (value / largest * 100.0 + 0.5) as i64 } else { 0 };
        if bars.peek(layer) != share {
            bars.set(layer, share);
        }
    }
}

fn clamp(value: f64, low: f64, high: f64) -> f64 {
    if value < low {
        low
    } else if value > high {
        high
    } else {
        value
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let depth = input["depth"].as_usize();
    let wiring = input["wiring"].as_str().to_string();
    let count = input["points"].as_i64();
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut net =
        DeepNetwork::new(depth, input["width"].as_usize(), wiring.clone(), &mut prng, input["start"].as_f64());
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for k in 0..count {
        let x = -1.0 + 2.0 * k as f64 / (count - 1) as f64;
        xs.push(x);
        ys.push(fmath::sin(fmath::PI * x));
    }

    t.legend("target", "The network's curve");
    let mut plane = t.plane("fit", &input["plane"]);
    let low = plane.y_min();
    let high = plane.y_max();
    for k in 0..xs.len() {
        plane.add(xs[k], ys[k]);
    }
    let mut bars = t.array("error signal per layer", vec![0; depth]);
    bars.pointer("nearest the input", 0);
    bars.pointer("nearest the output", depth - 1);
    let epochs = input["epochs"].as_i64();
    let chart = t.plot("loss", &["loss", "fitted below this"], "epoch", "mean squared error");
    chart.add("fitted below this", 0, FITTED);
    chart.add("fitted below this", epochs, FITTED);
    let rate = input["rate"].as_f64();
    let momentum = input["momentum"].as_f64();
    t.set("wiring", wiring.as_str());
    t.set("rate", rate);
    let growth = forward_growth(&net, &xs);
    t.set("signal after the last layer, % of the first", growth);
    if growth <= 2 && wiring == "plain" {
        t.note(
            "The signal has all but faded out by the last layer; the error signal fades the same way on its way back",
        );
    } else if growth >= 300 && wiring == "residual" {
        t.note(
            "Every layer adds to the signal it reads, so the signal grows from layer to layer, and so does the error \
             coming back",
        );
    } else if wiring == "residual+norm" {
        t.note("Every layer reads the signal rescaled to size 1, so what it adds does not grow with the signal");
    }

    let every = input["every"].as_i64();
    let mut first_loss = 0.0;
    let mut last_loss = 0.0;
    let mut silent = 0; // layers that no error signal entered at all in the last pass
    for epoch in 0..=epochs {
        let slopes = backward(&net, &xs, &ys);
        if slopes.loss.is_nan() || slopes.loss > LIMIT {
            t.set("epoch", epoch);
            t.note(format!(
                "The loss has passed {} at epoch {epoch}: the steps are throwing the weights further out each time",
                LIMIT as i64
            ));
            return;
        }
        if epoch == 0 {
            first_loss = slopes.loss;
        }
        last_loss = slopes.loss;
        silent = slopes.signal.iter().filter(|&&value| value == 0.0).count();
        if epoch % every == 0 || epoch == epochs {
            t.set("epoch", epoch);
            t.set("loss x 1000", (slopes.loss * 1000.0 + 0.5) as i64);
            chart.add("loss", epoch, slopes.loss);
            show_signal(&slopes.signal, &mut bars);
            let curve: Vec<(f64, f64)> = xs.iter().map(|&x| (x, clamp(net.predict(x), low, high))).collect();
            plane.path("curve", &curve, false, "target");
        }
        if epoch < epochs {
            update(&mut net, &slopes, rate, momentum);
        }
    }

    if last_loss > 0.5 * first_loss && bars.peek(0) <= STARVED {
        t.note("The loss has hardly moved: almost no error signal reaches the early layers, so they never learn");
    } else if last_loss > 0.5 * first_loss {
        t.note("The loss has hardly moved in these epochs");
    } else if last_loss < FITTED && silent > 0 && wiring != "plain" {
        t.note(format!(
            "The curve is fitted. Layers with every unit switched off (the empty bars): {silent} of {depth}. The skip connection carries the signal past them"
        ));
    } else if last_loss < FITTED {
        t.note("The curve is fitted");
    } else {
        t.note("The loss has fallen, but the curve is not fitted yet");
    }
}
