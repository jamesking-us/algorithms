//! Recurrent network: one small layer of tanh neurons fed its own previous state, unrolled over a sequence and trained by backpropagation through time.

use algoviz::prelude::*;

type Vector = Vec<f64>;

/// An Elman network: input x, a hidden state h of tanh neurons, and a linear output y.
///
/// h(t) = tanh(Wx·x(t) + Wh·h(t-1) + bh) and y(t) = v·h(t) + c, with h(0) = 0.
/// The same weights are used at every step: the hidden state is what carries the past.
struct Network {
    input_weights: Vector,
    recurrent_weights: Vec<Vector>,
    hidden_biases: Vector,
    output_weights: Vector,
    output_bias: f64,
}

impl Network {
    fn new(hidden: usize, prng: &mut Prng) -> Network {
        // Small random weights between -1 and 1: equal weights would stay equal for ever.
        // recurrent_weights[j][i] connects neuron i at the step before to neuron j now.
        let mut network = Network {
            input_weights: Vec::new(),
            recurrent_weights: Vec::new(),
            hidden_biases: Vec::new(),
            output_weights: Vec::new(),
            output_bias: 0.0,
        };
        for _ in 0..hidden {
            network.input_weights.push(prng.next_double() * 2.0 - 1.0);
            let mut row = Vec::new();
            for _ in 0..hidden {
                row.push(prng.next_double() * 2.0 - 1.0);
            }
            network.recurrent_weights.push(row);
            network.hidden_biases.push(prng.next_double() * 2.0 - 1.0);
        }
        for _ in 0..hidden {
            network.output_weights.push(prng.next_double() * 2.0 - 1.0);
        }
        network.output_bias = prng.next_double() * 2.0 - 1.0;
        network
    }

    fn hidden(&self) -> usize {
        self.hidden_biases.len()
    }

    /// The new hidden state from the input and the state one step before.
    fn step(&self, x: f64, before: &[f64]) -> Vector {
        let mut state = Vec::new();
        for j in 0..self.hidden() {
            let mut total = self.hidden_biases[j] + self.input_weights[j] * x;
            for i in 0..before.len() {
                total += self.recurrent_weights[j][i] * before[i];
            }
            state.push(fmath::tanh(total));
        }
        state
    }

    fn output(&self, state: &[f64]) -> f64 {
        let mut total = self.output_bias;
        for j in 0..state.len() {
            total += self.output_weights[j] * state[j];
        }
        total
    }

    /// The weights into the hidden layer as the picture draws them: from x first, then from each earlier state.
    fn cell_weights(&self) -> Vec<Vector> {
        let mut rows = Vec::new();
        for j in 0..self.hidden() {
            let mut row = vec![self.input_weights[j]];
            row.extend(self.recurrent_weights[j].iter().copied());
            rows.push(row);
        }
        rows
    }
}

/// Half the mean squared difference between output and target over the sequence.
fn loss(network: &Network, xs: &[f64], targets: &[f64]) -> f64 {
    let mut state = vec![0.0; network.hidden()];
    let mut total = 0.0;
    for t in 0..xs.len() {
        state = network.step(xs[t], &state);
        let difference = network.output(&state) - targets[t];
        total += 0.5 * difference * difference;
    }
    total / xs.len() as f64
}

/// Runs the network over the sequence and back again, showing each step on the picture and the tables.
struct Trainer {
    view: TracedNet,
    sequence: TracedGrid, // rows: input, target, output, error; one column per step
    states: TracedGrid,   // one row per hidden neuron; column 0 is the starting state
}

impl Trainer {
    /// Unroll the network over the sequence. Returns the hidden states, h(0) first, and the outputs.
    fn forward(&mut self, network: &Network) -> (Vec<Vector>, Vector) {
        let hidden = network.hidden();
        let mut history = vec![vec![0.0; hidden]];
        let mut outputs = Vec::new();
        for t in 0..self.sequence.cols() {
            let x = self.sequence.get_real(0, t);
            let mut inputs = vec![x];
            inputs.extend(history[t].iter().copied());
            self.view.activate(0, &inputs);
            let state = network.step(x, &history[t]);
            self.view.activate(1, &state);
            for j in 0..hidden {
                self.states.set_real(j, t + 1, state[j]);
            }
            let y = network.output(&state);
            self.view.activate(2, &[y]);
            self.sequence.set_real(2, t, y);
            history.push(state);
            outputs.push(y);
        }
        (history, outputs)
    }

    /// Backpropagation through time: walk the steps in reverse, passing blame from each state to the one before.
    ///
    /// The blame stops at the start of every chunk of `chunk` steps (truncated backpropagation),
    /// so no weight is ever changed to help an output more than `chunk` - 1 steps later.
    fn backward(
        &mut self,
        network: &mut Network,
        history: &[Vector],
        outputs: &[f64],
        targets: &[f64],
        rate: f64,
        chunk: usize,
    ) {
        let h = network.hidden();
        let steps = self.sequence.cols();
        let mut input_slope = vec![0.0; h];
        let mut recurrent_slope = vec![vec![0.0; h]; h];
        let mut bias_slope = vec![0.0; h];
        let mut output_slope = vec![0.0; h];
        let mut output_bias_slope = 0.0;
        let mut carried = vec![0.0; h]; // the blame passed back to h(t) from step t + 1
        for t in (0..steps).rev() {
            let error = outputs[t] - targets[t];
            self.sequence.set_real(3, t, error);
            self.view.error(2, &[error]);
            let state = &history[t + 1];
            let before = &history[t];
            // Blame on each neuron's weighted sum: from the output now, plus from the future, times the slope of tanh.
            let mut blame = Vec::new();
            for j in 0..h {
                blame.push((network.output_weights[j] * error + carried[j]) * (1.0 - state[j] * state[j]));
            }
            self.view.error(1, &blame);
            for j in 0..h {
                output_slope[j] += error * state[j];
                input_slope[j] += blame[j] * self.sequence.real_value(0, t);
                for i in 0..h {
                    recurrent_slope[j][i] += blame[j] * before[i];
                }
                bias_slope[j] += blame[j];
            }
            output_bias_slope += error;
            // Pass the blame back to the state one step earlier, unless this step starts a chunk.
            if t % chunk == 0 {
                carried = vec![0.0; h];
            } else {
                carried.clear();
                for i in 0..h {
                    let mut total = 0.0;
                    for j in 0..h {
                        total += network.recurrent_weights[j][i] * blame[j];
                    }
                    carried.push(total);
                }
            }
            let mut x_blame = 0.0;
            for j in 0..h {
                x_blame += network.input_weights[j] * blame[j];
            }
            let mut back = vec![x_blame];
            back.extend(carried.iter().copied());
            self.view.error(0, &back);
        }

        // Update: every weight moves against the average of its slopes over the sequence.
        let scale = rate / steps as f64;
        for j in 0..h {
            network.output_weights[j] -= scale * output_slope[j];
            network.input_weights[j] -= scale * input_slope[j];
            for i in 0..h {
                network.recurrent_weights[j][i] -= scale * recurrent_slope[j][i];
            }
            network.hidden_biases[j] -= scale * bias_slope[j];
        }
        network.output_bias -= scale * output_bias_slope;
        self.view.set_weights(1, &network.cell_weights(), &network.hidden_biases);
        self.view.set_weights(2, &[&network.output_weights], &[network.output_bias]);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    // The sequence is a table: the inputs in row 0, the targets in row 1, and rows for the outputs and errors.
    let sequence = t.grid("sequence", &input["sequence"]);
    let xs: Vector = (0..sequence.cols()).map(|k| sequence.real_value(0, k)).collect();
    let targets: Vector = (0..sequence.cols()).map(|k| sequence.real_value(1, k)).collect();
    let hidden = input["hidden"].as_usize();
    let chunk = input["chunk"].as_usize();
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut network = Network::new(hidden, &mut prng);

    let neurons: Vec<String> = (0..hidden).map(|j| format!("h{}", j + 1)).collect();
    let steps: Vec<String> = (0..=xs.len()).map(|k| k.to_string()).collect();
    let mut states = t.table("hidden state", &neurons, &steps);
    for j in 0..hidden {
        states.set_real(j, 0, 0.0);
    }
    let mut inputs = vec!["x".to_string()];
    for j in 0..hidden {
        inputs.push(format!("h{} before", j + 1));
    }
    let view = t.net("network", &[1 + hidden, hidden, 1], &inputs, &["y"]);
    view.set_weights(1, &network.cell_weights(), &network.hidden_biases);
    view.set_weights(2, &[&network.output_weights], &[network.output_bias]);
    let chart = t.plot("loss", &["loss"], "epoch", "loss");
    t.set("chunk", chunk);
    let mut trainer = Trainer { view, sequence, states };

    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    let rate = input["rate"].as_f64();
    chart.add("loss", 0, loss(&network, &xs, &targets));
    for epoch in 1..=epochs {
        t.set("epoch", epoch);
        let (history, outputs) = trainer.forward(&network);
        trainer.backward(&mut network, &history, &outputs, &targets, rate, chunk);
        if epoch == 1 {
            t.note("Later epochs repeat exactly these steps. From here on only the loss and the weights are shown");
            trainer.view.clear();
            t.pause(); // training goes on, but its steps are no longer recorded
        }
        if epoch % every == 0 || epoch == epochs {
            t.resume();
            t.set("epoch", epoch);
            trainer.view.set_weights(1, &network.cell_weights(), &network.hidden_biases);
            trainer.view.set_weights(2, &[&network.output_weights], &[network.output_bias]);
            chart.add("loss", epoch, loss(&network, &xs, &targets));
            t.pause();
        }
    }
    t.resume();

    // Run the trained network over the sequence once more and compare its outputs with the targets.
    trainer.view.clear();
    let outputs = trainer.forward(&network).1;
    for k in 0..xs.len() {
        let error = outputs[k] - targets[k];
        trainer.sequence.set_real(3, k, error);
        trainer.sequence.mark(2, k, if error.abs() < 0.25 { "done" } else { "rejected" });
    }
}
