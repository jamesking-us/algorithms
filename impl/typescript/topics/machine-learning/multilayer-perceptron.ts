// A multilayer perceptron trained by backpropagation: forward pass, error, backward pass, update.
import { Prng, fmath, type PlaneSpec, type TracedNet, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** An example: x, y and the class it belongs to, 0 or 1. */
type Example = [number, number, number];

/** Two inputs, one hidden layer of tanh neurons and a single sigmoid output. */
export class Network {
  // hiddenWeights[j][i] connects input i to hidden neuron j.
  readonly hiddenWeights: number[][] = [];
  readonly hiddenBiases: number[] = [];
  readonly outputWeights: number[] = [];
  outputBias: number;

  constructor(hidden: number, prng: Prng) {
    // Start from random weights between -2 and 2: equal weights would stay equal for ever.
    for (let j = 0; j < hidden; j++) {
      const first = prng.nextDouble() * 4.0 - 2.0;
      const second = prng.nextDouble() * 4.0 - 2.0;
      this.hiddenWeights.push([first, second]);
      this.hiddenBiases.push(prng.nextDouble() * 4.0 - 2.0);
    }
    for (let j = 0; j < hidden; j++) {
      this.outputWeights.push(prng.nextDouble() * 4.0 - 2.0);
    }
    this.outputBias = prng.nextDouble() * 4.0 - 2.0;
  }

  /** What each hidden neuron outputs for one input: tanh of its weighted sum. */
  hiddenOutputs(x: number, y: number): number[] {
    const outputs: number[] = [];
    for (let j = 0; j < this.hiddenWeights.length; j++) {
      const weights = this.hiddenWeights[j];
      outputs.push(fmath.tanh(this.hiddenBiases[j] + weights[0] * x + weights[1] * y));
    }
    return outputs;
  }

  /** The network's answer, between 0 and 1: the sigmoid of the output neuron's weighted sum. */
  output(hidden: number[]): number {
    let total = this.outputBias;
    for (let j = 0; j < this.outputWeights.length; j++) {
      total += this.outputWeights[j] * hidden[j];
    }
    return fmath.sigmoid(total);
  }

  predict(x: number, y: number): number {
    return this.output(this.hiddenOutputs(x, y));
  }

  /** One step of gradient descent on one example. */
  train(x: number, y: number, target: number, rate: number, view: TracedNet): void {
    // Forward pass: compute the output, layer by layer.
    view.clear();
    view.activate(0, [x, y]);
    const hidden = this.hiddenOutputs(x, y);
    view.activate(1, hidden);
    const output = this.output(hidden);
    view.activate(2, [output]);

    // Backward pass. With a sigmoid output and cross-entropy loss, the output's error is just this.
    const outputError = output - target;
    view.error(2, [outputError]);
    // Each hidden neuron is blamed in proportion to its weight, scaled by the slope of tanh.
    const hiddenErrors: number[] = [];
    for (let j = 0; j < hidden.length; j++) {
      hiddenErrors.push(outputError * this.outputWeights[j] * (1.0 - hidden[j] * hidden[j]));
    }
    view.error(1, hiddenErrors);

    // Update: move every weight against its share of the error.
    for (let j = 0; j < hidden.length; j++) {
      this.outputWeights[j] -= rate * outputError * hidden[j];
    }
    this.outputBias -= rate * outputError;
    view.setWeights(2, [this.outputWeights], [this.outputBias]);
    for (let j = 0; j < hidden.length; j++) {
      this.hiddenWeights[j][0] -= rate * hiddenErrors[j] * x;
      this.hiddenWeights[j][1] -= rate * hiddenErrors[j] * y;
      this.hiddenBiases[j] -= rate * hiddenErrors[j];
    }
    view.setWeights(1, this.hiddenWeights, this.hiddenBiases);
  }
}

/** Mean cross-entropy: small when confident and right, large when confident and wrong. */
function loss(network: Network, examples: Example[]): number {
  let total = 0.0;
  for (const [x, y, target] of examples) {
    let output = network.predict(x, y);
    output = Math.min(Math.max(output, 1e-12), 1.0 - 1e-12); // keep the logarithm finite when the network is certain
    if (target === 1) {
      total -= fmath.log(output);
    } else {
      total -= fmath.log(1.0 - output);
    }
  }
  return total / examples.length;
}

/** Show where training has got to: the weights, the loss, and the output for every possible input. */
function report(
  network: Network,
  examples: Example[],
  epoch: number,
  t: Tracer,
  view: TracedNet,
  surface: TracedPlane,
  chart: TracedPlot,
): void {
  t.set('epoch', epoch);
  view.setWeights(1, network.hiddenWeights, network.hiddenBiases);
  view.setWeights(2, [network.outputWeights], [network.outputBias]);
  surface.setField(25, 25, (x, y) => network.predict(x, y));
  chart.add('loss', epoch, loss(network, examples));
}

/** Train for a number of epochs. Every step of the first is shown, then a report every few epochs. */
function train(
  network: Network,
  examples: Example[],
  epochs: number,
  rate: number,
  every: number,
  t: Tracer,
  view: TracedNet,
  surface: TracedPlane,
  chart: TracedPlot,
): void {
  report(network, examples, 0, t, view, surface, chart);
  for (let epoch = 1; epoch <= epochs; epoch++) {
    for (const [x, y, target] of examples) {
      network.train(x, y, target, rate, view);
    }
    if (epoch === 1) {
      t.note('Later epochs repeat exactly these steps. From here on only the results are shown');
      view.clear();
      t.pause(); // training goes on, but its steps are no longer recorded
    }
    if (epoch % every === 0 || epoch === epochs) {
      t.resume();
      report(network, examples, epoch, t, view, surface, chart);
      t.pause();
    }
  }
  t.resume();
}

interface Input {
  examples: Example[];
  hidden: number;
  seed: number;
  plane: PlaneSpec;
  epochs: number;
  rate: number;
  every: number;
}

export function run(input: Input, t: Tracer): void {
  const examples = input.examples;
  const hidden = input.hidden;
  const network = new Network(hidden, new Prng(input.seed));
  const view = t.net('network', [2, hidden, 1], ['x', 'y'], ['class']);
  const surface = t.plane('output', input.plane);
  const points: number[] = [];
  for (const [x, y, target] of examples) {
    const point = surface.add(x, y);
    surface.group(point, Math.trunc(target));
    points.push(point);
  }
  const chart = t.plot('loss', ['loss'], 'epoch', 'loss');
  train(network, examples, input.epochs, input.rate, input.every, t, view, surface, chart);

  // Ask the trained network about each example in turn.
  for (let k = 0; k < examples.length; k++) {
    const [x, y, target] = examples[k];
    view.clear();
    view.activate(0, [x, y]);
    const hiddenValues = network.hiddenOutputs(x, y);
    view.activate(1, hiddenValues);
    const output = network.output(hiddenValues);
    view.activate(2, [output]);
    surface.mark(points[k], output >= 0.5 === (target === 1) ? 'done' : 'rejected');
  }
}
