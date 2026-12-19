// Linear probe: train a logistic regression on a layer's activations to see what can be read from them with a straight cut.
//
// The network is small and fixed: its weights are the input. Random points are run through it, the activations
// of each hidden layer are kept, and a probe (one weight per unit and a bias) is trained at each layer to
// predict a property of the point. Accuracy is measured on points the probe never saw. The same probe is then
// trained on shuffled labels: whatever it scores there, it scores by memorising.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const READABLE = 90; // held-out accuracy, in percent, from which a property counts as read by the probe

interface LayerSpec {
  weights: number[][];
  biases: number[];
}

/** Fully connected layers: each hidden layer is a ReLU of weights · (the layer before) + biases, and the
 * output layer is the same sum without the ReLU. */
class Network {
  readonly weights: number[][][];
  readonly biases: number[][];

  constructor(layers: LayerSpec[]) {
    this.weights = layers.map((layer) => layer.weights);
    this.biases = layers.map((layer) => layer.biases);
  }

  /** The values of every layer for one input point: the hidden layers in order, then the output. */
  activations(point: number[]): number[][] {
    const result: number[][] = [];
    let values = point;
    const last = this.weights.length - 1;
    for (let k = 0; k < this.weights.length; k++) {
      const layer: number[] = [];
      for (let j = 0; j < this.weights[k].length; j++) {
        let total = this.biases[k][j];
        for (let i = 0; i < values.length; i++) {
          total += this.weights[k][j][i] * values[i];
        }
        layer.push(k === last || total > 0.0 ? total : 0.0);
      }
      result.push(layer);
      values = layer;
    }
    return result;
  }
}

/** The property the probe is asked to predict. Each is a fact about the input point alone. */
function hasProperty(kind: string, point: number[]): boolean {
  const x = point[0];
  const y = point[1];
  if (kind === 'same sign') {
    return x * y > 0.0;
  }
  if (kind === 'right half') {
    return x > 0.0;
  }
  if (kind === 'checkerboard') {
    // Squares half a unit wide, alternately in and out.
    const column = Math.trunc((x + 1.0) * 2.0);
    const row = Math.trunc((y + 1.0) * 2.0);
    return (column + row) % 2 === 0;
  }
  return x + y > 0.0; // "upper right"
}

/** log(sigmoid(x)), arranged so that neither tail overflows. */
function logSigmoid(x: number): number {
  if (x >= 0.0) {
    return -fmath.log(1.0 + fmath.exp(-x));
  }
  return x - fmath.log(1.0 + fmath.exp(x));
}

/** Logistic regression: a weight for each unit of the layer, and a bias. */
class Probe {
  readonly weights: number[];
  bias = 0.0;

  constructor(width: number) {
    this.weights = new Array<number>(width).fill(0.0);
  }

  score(activation: number[]): number {
    let total = this.bias;
    for (let i = 0; i < this.weights.length; i++) {
      total += this.weights[i] * activation[i];
    }
    return total;
  }

  predicts(activation: number[]): boolean {
    return this.score(activation) > 0.0;
  }

  /** The mean of -log(probability given to the true label). */
  loss(activations: number[][], labels: boolean[]): number {
    let total = 0.0;
    for (let k = 0; k < labels.length; k++) {
      const score = this.score(activations[k]);
      total -= labels[k] ? logSigmoid(score) : logSigmoid(-score);
    }
    return total / labels.length;
  }

  /** One step of gradient descent on the loss over all the training points. */
  step(activations: number[][], labels: boolean[], rate: number): void {
    const slope = new Array<number>(this.weights.length).fill(0.0);
    let biasSlope = 0.0;
    for (let k = 0; k < labels.length; k++) {
      const error = fmath.sigmoid(this.score(activations[k])) - (labels[k] ? 1.0 : 0.0);
      for (let i = 0; i < slope.length; i++) {
        slope[i] += error * activations[k][i];
      }
      biasSlope += error;
    }
    const count = labels.length;
    for (let i = 0; i < slope.length; i++) {
      this.weights[i] -= (rate * slope[i]) / count;
    }
    this.bias -= (rate * biasSlope) / count;
  }

  accuracy(activations: number[][], labels: boolean[]): number {
    let right = 0;
    for (let k = 0; k < labels.length; k++) {
      if (this.predicts(activations[k]) === labels[k]) {
        right += 1;
      }
    }
    return right / labels.length;
  }
}

/** Fit the probe, adding its loss to the chart every `every` epochs. */
function train(
  probe: Probe,
  activations: number[][],
  labels: boolean[],
  rate: number,
  epochs: number,
  every: number,
  chart: TracedPlot,
  name: string,
): void {
  chart.add(name, 0, probe.loss(activations, labels));
  for (let epoch = 1; epoch <= epochs; epoch++) {
    probe.step(activations, labels, rate);
    if (epoch % every === 0 || epoch === epochs) {
      chart.add(name, epoch, probe.loss(activations, labels));
    }
  }
}

/** A share as a whole percentage, rounded half away from zero. */
function percent(share: number): number {
  const scaled = share * 100.0;
  return scaled >= 0.0 ? Math.trunc(scaled + 0.5) : -Math.trunc(-scaled + 0.5);
}

/** Newton's method for the square root: the same steps in every language. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let guess = x > 1.0 ? x : 1.0;
  for (let i = 0; i < 80; i++) {
    const better = 0.5 * (guess + x / guess);
    if (better >= guess) {
      break;
    }
    guess = better;
  }
  return guess;
}

/** The cosine of the angle between two directions; 0 if either has no length. */
function cosine(a: number[], b: number[]): number {
  let dot = 0.0;
  let aSquare = 0.0;
  let bSquare = 0.0;
  for (let i = 0; i < a.length; i++) {
    dot += a[i] * b[i];
    aSquare += a[i] * a[i];
    bSquare += b[i] * b[i];
  }
  const length = squareRoot(aSquare) * squareRoot(bSquare);
  return length > 0.0 ? dot / length : 0.0;
}

/** Points spread evenly over the square from -1 to 1. */
function makePoints(prng: Prng, count: number): number[][] {
  const points: number[][] = [];
  for (let k = 0; k < count; k++) {
    const x = 2.0 * prng.nextDouble() - 1.0;
    const y = 2.0 * prng.nextDouble() - 1.0;
    points.push([x, y]);
  }
  return points;
}

/** The same labels dealt out to the points at random: the control task. */
function shuffled(labels: boolean[], prng: Prng): boolean[] {
  const copy = [...labels];
  prng.shuffle(copy);
  return copy;
}

/** Mark the held-out points this probe gets wrong, and clear the marks of the probe before. */
function showMistakes(probe: Probe, activations: number[][], labels: boolean[], plane: TracedPlane, dots: number[]): void {
  const wrong: number[] = [];
  for (let k = 0; k < dots.length; k++) {
    if (probe.predicts(activations[k]) !== labels[k]) {
      wrong.push(dots[k]);
    }
  }
  plane.markAll(dots, 'idle');
  if (wrong.length > 0) {
    plane.markAll(wrong, 'target');
  }
}

interface Input {
  layers: LayerSpec[];
  property: string;
  seed: number;
  train: number;
  held_out: number;
  outputs: string[];
  plane: PlaneSpec;
  probed: number[];
  rate: number;
  epochs: number;
  every: number;
}

export function run(input: Input, t: Tracer): void {
  const network = new Network(input.layers);
  const kind = input.property;
  const prng = new Prng(input.seed);
  const trainPoints = makePoints(prng, input.train);
  const testPoints = makePoints(prng, input.held_out);
  const trainLabels = trainPoints.map((p) => hasProperty(kind, p));
  const testLabels = testPoints.map((p) => hasProperty(kind, p));
  const controlTrain = shuffled(trainLabels, prng);
  const controlTest = shuffled(testLabels, prng);
  const trainActivations = trainPoints.map((p) => network.activations(p));
  const testActivations = testPoints.map((p) => network.activations(p));
  t.legend('target', 'Probe wrong');
  t.legend('done', 'Read by the probe');

  const depth = input.layers.length;
  const sizes = [2, ...input.layers.map((layer) => layer.biases.length)];
  const net = t.net('network', sizes, ['x', 'y'], input.outputs);
  for (let k = 0; k < depth; k++) {
    net.setWeights(k + 1, network.weights[k], network.biases[k]);
  }
  net.activate(0, testPoints[0]);
  for (let k = 0; k < depth; k++) {
    net.activate(k + 1, testActivations[0][k]);
  }
  const plane = t.plane('held-out points', input.plane);
  const dots: number[] = [];
  for (let k = 0; k < testPoints.length; k++) {
    dots.push(plane.add(testPoints[k][0], testPoints[k][1], null, testLabels[k] ? 'diamond' : 'dot'));
  }
  t.set('property', kind);
  t.note(`Diamonds have the property '${kind}', dots do not; the probes never train on these points`);

  const probed = input.probed;
  const names = probed.map((layer) => `layer ${layer}`);
  const chart = t.plot('probe loss', [...names, ...names.map((name) => name + ' shuffled')], 'epoch', 'loss on the training points');
  const table = t.table('accuracy', names, ['train %', 'held-out %', 'shuffled train %', 'shuffled held-out %']);
  const heldOut: number[] = [];
  const memorised: number[] = [];
  let overlap = 0;
  let compared = false; // whether the last probe could be compared with the output weights
  for (let row = 0; row < probed.length; row++) {
    const layer = probed[row] - 1;
    const inputs = trainActivations.map((a) => a[layer]);
    const tests = testActivations.map((a) => a[layer]);

    const probe = new Probe(inputs[0].length);
    train(probe, inputs, trainLabels, input.rate, input.epochs, input.every, chart, names[row]);
    table.set(row, 0, percent(probe.accuracy(inputs, trainLabels)));
    const accuracy = percent(probe.accuracy(tests, testLabels));
    table.set(row, 1, accuracy);
    showMistakes(probe, tests, testLabels, plane, dots);
    heldOut.push(accuracy);
    if (accuracy >= READABLE) {
      table.mark(row, 1, 'done');
    }

    // The control: the same activations, the same number of each label, but no rule joining them.
    const control = new Probe(inputs[0].length);
    train(control, inputs, controlTrain, input.rate, input.epochs, input.every, chart, names[row] + ' shuffled');
    const fitted = percent(control.accuracy(inputs, controlTrain));
    table.set(row, 2, fitted);
    table.set(row, 3, percent(control.accuracy(tests, controlTest)));
    memorised.push(fitted);

    if (probed[row] === depth - 1 && network.weights[depth - 1].length === 1 && accuracy >= READABLE) {
      // The output is a weighted sum of this layer: does it read along the direction the probe found?
      overlap = percent(cosine(probe.weights, network.weights[depth - 1][0]));
      compared = true;
    }
  }

  let best = 0;
  let worst = heldOut[0];
  for (let row = 0; row < probed.length; row++) {
    if (heldOut[row] > heldOut[best]) {
      best = row;
    }
    if (heldOut[row] < worst) {
      worst = heldOut[row];
    }
  }
  if (memorised[best] >= READABLE) {
    t.note(`The same probe fits ${memorised[best]}% of shuffled labels on its training points: a high training accuracy proves nothing here`);
  } else if (heldOut[best] < READABLE) {
    t.note(`No probe here reads '${kind}' (${heldOut[best]}% held out at best): a probe finds only what is laid out along a line`);
  } else if (worst >= READABLE) {
    t.note(`'${kind}' can be read with a straight cut at every layer probed`);
  } else {
    t.note(`'${kind}' can be read with a straight cut at ${names[best]} (${heldOut[best]}%); the other probes fall short`);
  }
  if (compared) {
    t.set('probe along output weights %', overlap);
    if (-50 < overlap && overlap < 50) {
      t.note(`The output's weights are almost at right angles to the probe's (${overlap}%): readable here, but the output does not read along this direction`);
    } else {
      t.note(`The output's weights run along the probe's direction (${overlap}%): the network computes its answer along it`);
    }
  }
}
