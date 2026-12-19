// Recurrent network: one small layer of tanh neurons fed its own previous state, unrolled over a sequence and trained by backpropagation through time.
import { Prng, fmath, type GridSpec, type TracedGrid, type TracedNet, type Tracer } from '#algoviz';

/**
 * An Elman network: input x, a hidden state h of tanh neurons, and a linear output y.
 *
 * h(t) = tanh(Wx·x(t) + Wh·h(t-1) + bh) and y(t) = v·h(t) + c, with h(0) = 0.
 * The same weights are used at every step: the hidden state is what carries the past.
 */
class Network {
  readonly inputWeights: number[] = [];
  // recurrentWeights[j][i] connects neuron i at the step before to neuron j now.
  readonly recurrentWeights: number[][] = [];
  readonly hiddenBiases: number[] = [];
  readonly outputWeights: number[] = [];
  outputBias: number;

  constructor(hidden: number, prng: Prng) {
    // Small random weights between -1 and 1: equal weights would stay equal for ever.
    for (let j = 0; j < hidden; j++) {
      this.inputWeights.push(prng.nextDouble() * 2.0 - 1.0);
      const row: number[] = [];
      for (let i = 0; i < hidden; i++) {
        row.push(prng.nextDouble() * 2.0 - 1.0);
      }
      this.recurrentWeights.push(row);
      this.hiddenBiases.push(prng.nextDouble() * 2.0 - 1.0);
    }
    for (let j = 0; j < hidden; j++) {
      this.outputWeights.push(prng.nextDouble() * 2.0 - 1.0);
    }
    this.outputBias = prng.nextDouble() * 2.0 - 1.0;
  }

  /** The new hidden state from the input and the state one step before. */
  step(x: number, before: number[]): number[] {
    const state: number[] = [];
    for (let j = 0; j < this.hiddenBiases.length; j++) {
      let total = this.hiddenBiases[j] + this.inputWeights[j] * x;
      for (let i = 0; i < before.length; i++) {
        total += this.recurrentWeights[j][i] * before[i];
      }
      state.push(fmath.tanh(total));
    }
    return state;
  }

  output(state: number[]): number {
    let total = this.outputBias;
    for (let j = 0; j < state.length; j++) {
      total += this.outputWeights[j] * state[j];
    }
    return total;
  }

  /** The weights into the hidden layer as the picture draws them: from x first, then from each earlier state. */
  cellWeights(): number[][] {
    return this.hiddenBiases.map((_, j) => [this.inputWeights[j], ...this.recurrentWeights[j]]);
  }
}

/** Half the mean squared difference between output and target over the sequence. */
function loss(network: Network, xs: number[], targets: number[]): number {
  let state = new Array<number>(network.hiddenBiases.length).fill(0.0);
  let total = 0.0;
  for (let t = 0; t < xs.length; t++) {
    state = network.step(xs[t], state);
    const difference = network.output(state) - targets[t];
    total += 0.5 * difference * difference;
  }
  return total / xs.length;
}

/** Runs the network over the sequence and back again, showing each step on the picture and the tables. */
class Trainer {
  readonly network: Network;
  readonly view: TracedNet;
  readonly sequence: TracedGrid; // rows: input, target, output, error; one column per step
  readonly states: TracedGrid; // one row per hidden neuron; column 0 is the starting state

  constructor(network: Network, view: TracedNet, sequence: TracedGrid, states: TracedGrid) {
    this.network = network;
    this.view = view;
    this.sequence = sequence;
    this.states = states;
  }

  /** Unroll the network over the sequence. Returns the hidden states, h(0) first, and the outputs. */
  forward(): [number[][], number[]] {
    const hidden = this.network.hiddenBiases.length;
    const history = [new Array<number>(hidden).fill(0.0)];
    const outputs: number[] = [];
    for (let t = 0; t < this.sequence.cols(); t++) {
      const x = this.sequence.getReal(0, t);
      this.view.activate(0, [x, ...history[t]]);
      const state = this.network.step(x, history[t]);
      this.view.activate(1, state);
      for (let j = 0; j < hidden; j++) {
        this.states.setReal(j, t + 1, state[j]);
      }
      const y = this.network.output(state);
      this.view.activate(2, [y]);
      this.sequence.setReal(2, t, y);
      history.push(state);
      outputs.push(y);
    }
    return [history, outputs];
  }

  /**
   * Backpropagation through time: walk the steps in reverse, passing blame from each state to the one before.
   *
   * The blame stops at the start of every chunk of `chunk` steps (truncated backpropagation),
   * so no weight is ever changed to help an output more than `chunk` - 1 steps later.
   */
  backward(history: number[][], outputs: number[], targets: number[], rate: number, chunk: number): void {
    const network = this.network;
    const hidden = network.hiddenBiases.length;
    const steps = this.sequence.cols();
    const inputSlope = new Array<number>(hidden).fill(0.0);
    const recurrentSlope: number[][] = [];
    for (let j = 0; j < hidden; j++) {
      recurrentSlope.push(new Array<number>(hidden).fill(0.0));
    }
    const biasSlope = new Array<number>(hidden).fill(0.0);
    const outputSlope = new Array<number>(hidden).fill(0.0);
    let outputBiasSlope = 0.0;
    let carried = new Array<number>(hidden).fill(0.0); // the blame passed back to h(t) from step t + 1
    for (let t = steps - 1; t >= 0; t--) {
      const error = outputs[t] - targets[t];
      this.sequence.setReal(3, t, error);
      this.view.error(2, [error]);
      const state = history[t + 1];
      const before = history[t];
      // Blame on each neuron's weighted sum: from the output now, plus from the future, times the slope of tanh.
      const blame: number[] = [];
      for (let j = 0; j < hidden; j++) {
        blame.push((network.outputWeights[j] * error + carried[j]) * (1.0 - state[j] * state[j]));
      }
      this.view.error(1, blame);
      for (let j = 0; j < hidden; j++) {
        outputSlope[j] += error * state[j];
        inputSlope[j] += blame[j] * this.sequence.realValue(0, t);
        for (let i = 0; i < hidden; i++) {
          recurrentSlope[j][i] += blame[j] * before[i];
        }
        biasSlope[j] += blame[j];
      }
      outputBiasSlope += error;
      // Pass the blame back to the state one step earlier, unless this step starts a chunk.
      if (t % chunk === 0) {
        carried = new Array<number>(hidden).fill(0.0);
      } else {
        carried = [];
        for (let i = 0; i < hidden; i++) {
          let total = 0.0;
          for (let j = 0; j < hidden; j++) {
            total += network.recurrentWeights[j][i] * blame[j];
          }
          carried.push(total);
        }
      }
      let xBlame = 0.0;
      for (let j = 0; j < hidden; j++) {
        xBlame += network.inputWeights[j] * blame[j];
      }
      this.view.error(0, [xBlame, ...carried]);
    }

    // Update: every weight moves against the average of its slopes over the sequence.
    const scale = rate / steps;
    for (let j = 0; j < hidden; j++) {
      network.outputWeights[j] -= scale * outputSlope[j];
      network.inputWeights[j] -= scale * inputSlope[j];
      for (let i = 0; i < hidden; i++) {
        network.recurrentWeights[j][i] -= scale * recurrentSlope[j][i];
      }
      network.hiddenBiases[j] -= scale * biasSlope[j];
    }
    network.outputBias -= scale * outputBiasSlope;
    this.view.setWeights(1, network.cellWeights(), network.hiddenBiases);
    this.view.setWeights(2, [network.outputWeights], [network.outputBias]);
  }
}

interface Input {
  sequence: GridSpec;
  hidden: number;
  chunk: number;
  seed: number;
  epochs: number;
  every: number;
  rate: number;
}

export function run(input: Input, t: Tracer): void {
  // The sequence is a table: the inputs in row 0, the targets in row 1, and rows for the outputs and errors.
  const sequence = t.grid('sequence', input.sequence);
  const xs: number[] = [];
  const targets: number[] = [];
  for (let k = 0; k < sequence.cols(); k++) {
    xs.push(sequence.realValue(0, k));
  }
  for (let k = 0; k < sequence.cols(); k++) {
    targets.push(sequence.realValue(1, k));
  }
  const hidden = input.hidden;
  const chunk = input.chunk;
  const network = new Network(hidden, new Prng(input.seed));

  const neuronNames: string[] = [];
  const beforeNames: string[] = [];
  for (let j = 0; j < hidden; j++) {
    neuronNames.push('h' + String(j + 1));
    beforeNames.push('h' + String(j + 1) + ' before');
  }
  const stepNames: string[] = [];
  for (let k = 0; k <= xs.length; k++) {
    stepNames.push(String(k));
  }
  const states = t.table('hidden state', neuronNames, stepNames);
  for (let j = 0; j < hidden; j++) {
    states.setReal(j, 0, 0.0);
  }
  const view = t.net('network', [1 + hidden, hidden, 1], ['x', ...beforeNames], ['y']);
  view.setWeights(1, network.cellWeights(), network.hiddenBiases);
  view.setWeights(2, [network.outputWeights], [network.outputBias]);
  const chart = t.plot('loss', ['loss'], 'epoch', 'loss');
  t.set('chunk', chunk);
  const trainer = new Trainer(network, view, sequence, states);

  const epochs = input.epochs;
  const every = input.every;
  const rate = input.rate;
  chart.add('loss', 0, loss(network, xs, targets));
  for (let epoch = 1; epoch <= epochs; epoch++) {
    t.set('epoch', epoch);
    const [history, outputs] = trainer.forward();
    trainer.backward(history, outputs, targets, rate, chunk);
    if (epoch === 1) {
      t.note('Later epochs repeat exactly these steps. From here on only the loss and the weights are shown');
      view.clear();
      t.pause(); // training goes on, but its steps are no longer recorded
    }
    if (epoch % every === 0 || epoch === epochs) {
      t.resume();
      t.set('epoch', epoch);
      view.setWeights(1, network.cellWeights(), network.hiddenBiases);
      view.setWeights(2, [network.outputWeights], [network.outputBias]);
      chart.add('loss', epoch, loss(network, xs, targets));
      t.pause();
    }
  }
  t.resume();

  // Run the trained network over the sequence once more and compare its outputs with the targets.
  view.clear();
  const [, outputs] = trainer.forward();
  for (let k = 0; k < xs.length; k++) {
    const error = outputs[k] - targets[k];
    sequence.setReal(3, k, error);
    sequence.mark(2, k, Math.abs(error) < 0.25 ? 'done' : 'rejected');
  }
}
