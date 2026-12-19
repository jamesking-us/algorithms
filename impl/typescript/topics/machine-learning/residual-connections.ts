// Residual connections and normalisation: what lets a deep, narrow network train at all.
//
// One network, three wirings, the same starting weights. Plain: each layer replaces the signal,
// h = ReLU(W·h + b). Residual: each layer adds to it, h = h + ReLU(W·h + b). Residual with normalisation:
// the layer reads the signal rescaled to size 1, h = h + ReLU(W·(h / rms(h)) + b). Gradient descent with
// momentum fits a curve; the bars show how much of the error signal reaches each layer on the way back.
import { Prng, fmath, type PlaneSpec, type TracedArray, type Tracer } from '#algoviz';

const LIMIT = 10000.0; // a loss above this (or not a number) means training has blown up
const FITTED = 0.02; // a loss below this counts as having fitted the curve
const STARVED = 5; // a first layer whose bar is this low (percent of the largest) gets next to no error signal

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

/** `count` zeros. */
function zeros(count: number): number[] {
  return new Array<number>(count).fill(0.0);
}

/** `depth` square matrices of zeros, `width` by `width`. */
function zeroLayers(depth: number, width: number): number[][][] {
  const result: number[][][] = [];
  for (let layer = 0; layer < depth; layer++) {
    const rows: number[][] = [];
    for (let j = 0; j < width; j++) {
      rows.push(zeros(width));
    }
    result.push(rows);
  }
  return result;
}

/** What one forward pass leaves behind: the signal after each layer, and each layer's input and output. */
class Pass {
  readonly streams: number[][] = []; // streams[k] is the signal entering layer k; the last one feeds the output
  readonly sizes: number[] = []; // the size each layer divided its input by (1 unless normalising)
  readonly reads: number[][] = []; // what each layer read
  readonly branches: number[][] = []; // what each layer computed
  output = 0.0;
}

/** One number in, `depth` layers of `width` units, one number out. */
class DeepNetwork {
  readonly depth: number;
  readonly width: number;
  readonly wiring: string;
  readonly wIn: number[] = [];
  readonly bIn: number[];
  readonly weights: number[][][] = [];
  readonly biases: number[][];
  readonly wOut: number[] = [];
  bOut = 0.0;
  // One velocity per parameter, for momentum.
  readonly vWIn: number[];
  readonly vBIn: number[];
  readonly vWeights: number[][][];
  readonly vBiases: number[][];
  readonly vWOut: number[];
  vBOut = 0.0;

  constructor(depth: number, width: number, wiring: string, prng: Prng, scale: number) {
    this.depth = depth;
    this.width = width;
    this.wiring = wiring;
    for (let i = 0; i < width; i++) {
      this.wIn.push(prng.nextGaussian());
    }
    this.bIn = zeros(width);
    for (let layer = 0; layer < depth; layer++) {
      const rows: number[][] = [];
      for (let j = 0; j < width; j++) {
        const row: number[] = [];
        for (let i = 0; i < width; i++) {
          row.push(prng.nextGaussian() * scale);
        }
        rows.push(row);
      }
      this.weights.push(rows);
    }
    this.biases = [];
    for (let layer = 0; layer < depth; layer++) {
      this.biases.push(zeros(width));
    }
    for (let i = 0; i < width; i++) {
      this.wOut.push(prng.nextGaussian() * 0.5);
    }
    this.vWIn = zeros(width);
    this.vBIn = zeros(width);
    this.vWeights = zeroLayers(depth, width);
    this.vBiases = [];
    for (let layer = 0; layer < depth; layer++) {
      this.vBiases.push(zeros(width));
    }
    this.vWOut = zeros(width);
  }

  /** Run one input through the network, keeping what the backward pass will need. */
  forward(x: number): Pass {
    const run = new Pass();
    let h: number[] = [];
    for (let i = 0; i < this.width; i++) {
      h.push(this.wIn[i] * x + this.bIn[i]);
    }
    run.streams.push(h);
    for (let layer = 0; layer < this.depth; layer++) {
      let size = 1.0;
      let read = h;
      if (this.wiring === 'residual+norm') {
        let total = 0.0;
        for (let i = 0; i < this.width; i++) {
          total += h[i] * h[i];
        }
        size = squareRoot(total / this.width + 1e-6);
        read = h.map((value) => value / size);
      }
      const branch: number[] = [];
      for (let j = 0; j < this.width; j++) {
        let total = this.biases[layer][j];
        for (let i = 0; i < this.width; i++) {
          total += this.weights[layer][j][i] * read[i];
        }
        branch.push(total > 0.0 ? total : 0.0);
      }
      run.sizes.push(size);
      run.reads.push(read);
      run.branches.push(branch);
      const before = h;
      h = this.wiring === 'plain' ? branch : before.map((value, i) => value + branch[i]);
      run.streams.push(h);
    }
    let total = this.bOut;
    for (let i = 0; i < this.width; i++) {
      total += this.wOut[i] * h[i];
    }
    run.output = total;
    return run;
  }

  predict(x: number): number {
    return this.forward(x).output;
  }
}

/** The slope of the loss for every parameter, summed over the examples, and the error signal per layer. */
class Slopes {
  readonly wIn: number[];
  readonly bIn: number[];
  readonly weights: number[][][];
  readonly biases: number[][] = [];
  readonly wOut: number[];
  bOut = 0.0;
  readonly signal: number[]; // the mean size of the error arriving at each layer's units
  loss = 0.0;

  constructor(depth: number, width: number) {
    this.wIn = zeros(width);
    this.bIn = zeros(width);
    this.weights = zeroLayers(depth, width);
    for (let layer = 0; layer < depth; layer++) {
      this.biases.push(zeros(width));
    }
    this.wOut = zeros(width);
    this.signal = zeros(depth);
  }
}

/** Backpropagation over all the examples: the mean squared error and its slope for every parameter. */
function backward(net: DeepNetwork, xs: number[], ys: number[]): Slopes {
  const slopes = new Slopes(net.depth, net.width);
  const count = xs.length;
  const width = net.width;
  for (let k = 0; k < count; k++) {
    const run = net.forward(xs[k]);
    const error = run.output - ys[k];
    slopes.loss += (error * error) / count;
    const dOut = (2.0 * error) / count;
    slopes.bOut += dOut;
    const last = run.streams[net.depth];
    let dStream: number[] = []; // the slope of the loss for the signal leaving the current layer
    for (let i = 0; i < width; i++) {
      slopes.wOut[i] += dOut * last[i];
      dStream.push(dOut * net.wOut[i]);
    }
    for (let layer = net.depth - 1; layer >= 0; layer--) {
      // Through the ReLU: a unit that is switched off passes nothing back.
      const after = dStream;
      const dBranch = run.branches[layer].map((value, j) => (value > 0.0 ? after[j] : 0.0));
      let dRead = zeros(width);
      for (let j = 0; j < width; j++) {
        slopes.signal[layer] += Math.abs(dBranch[j]) / width;
        slopes.biases[layer][j] += dBranch[j];
        for (let i = 0; i < width; i++) {
          slopes.weights[layer][j][i] += dBranch[j] * run.reads[layer][i];
          dRead[i] += dBranch[j] * net.weights[layer][j][i];
        }
      }
      if (net.wiring === 'residual+norm') {
        // Through h / rms(h): the part of the slope along h itself is removed.
        const h = run.streams[layer];
        const size = run.sizes[layer];
        let along = 0.0;
        for (let i = 0; i < width; i++) {
          along += dRead[i] * h[i];
        }
        dRead = dRead.map((value, i) => value / size - (h[i] * along) / (width * size * size * size));
      }
      if (net.wiring === 'plain') {
        dStream = dRead;
      } else {
        // The skip connection: the slope passes straight through, and the layer's own share is added.
        const read = dRead;
        dStream = after.map((value, i) => value + read[i]);
      }
    }
    for (let i = 0; i < width; i++) {
      slopes.wIn[i] += dStream[i] * xs[k];
      slopes.bIn[i] += dStream[i];
    }
  }
  return slopes;
}

/** One step of gradient descent with momentum on every parameter. */
function update(net: DeepNetwork, slopes: Slopes, rate: number, momentum: number): void {
  const width = net.width;
  for (let i = 0; i < width; i++) {
    net.vWIn[i] = momentum * net.vWIn[i] - rate * slopes.wIn[i];
    net.wIn[i] += net.vWIn[i];
    net.vBIn[i] = momentum * net.vBIn[i] - rate * slopes.bIn[i];
    net.bIn[i] += net.vBIn[i];
    net.vWOut[i] = momentum * net.vWOut[i] - rate * slopes.wOut[i];
    net.wOut[i] += net.vWOut[i];
  }
  net.vBOut = momentum * net.vBOut - rate * slopes.bOut;
  net.bOut += net.vBOut;
  for (let layer = 0; layer < net.depth; layer++) {
    for (let j = 0; j < width; j++) {
      net.vBiases[layer][j] = momentum * net.vBiases[layer][j] - rate * slopes.biases[layer][j];
      net.biases[layer][j] += net.vBiases[layer][j];
      for (let i = 0; i < width; i++) {
        net.vWeights[layer][j][i] = momentum * net.vWeights[layer][j][i] - rate * slopes.weights[layer][j][i];
        net.weights[layer][j][i] += net.vWeights[layer][j][i];
      }
    }
  }
}

/** The mean size of the signal leaving the last layer, as a percentage of its size entering the first. */
function forwardGrowth(net: DeepNetwork, xs: number[]): number {
  let first = 0.0;
  let last = 0.0;
  for (const x of xs) {
    const run = net.forward(x);
    for (let i = 0; i < net.width; i++) {
      first += Math.abs(run.streams[0][i]);
      last += Math.abs(run.streams[net.depth][i]);
    }
  }
  if (first === 0.0) {
    return 0;
  }
  return Math.trunc((last / first) * 100.0 + 0.5);
}

/** Each layer's error signal as a percentage of the largest; only the bars that change are rewritten. */
function showSignal(signal: number[], bars: TracedArray): void {
  let largest = 0.0;
  for (const value of signal) {
    if (value > largest) {
      largest = value;
    }
  }
  for (let layer = 0; layer < signal.length; layer++) {
    const share = largest > 0.0 ? Math.trunc((signal[layer] / largest) * 100.0 + 0.5) : 0;
    if (bars.peek(layer) !== share) {
      bars.set(layer, share);
    }
  }
}

function clamp(value: number, low: number, high: number): number {
  return value < low ? low : value > high ? high : value;
}

interface Input {
  depth: number;
  wiring: string;
  points: number;
  seed: number;
  width: number;
  start: number;
  plane: PlaneSpec;
  epochs: number;
  rate: number;
  every: number;
  momentum: number;
}

export function run(input: Input, t: Tracer): void {
  const depth = input.depth;
  const wiring = input.wiring;
  const count = input.points;
  const prng = new Prng(input.seed);
  const net = new DeepNetwork(depth, input.width, wiring, prng, input.start);
  const xs: number[] = [];
  for (let k = 0; k < count; k++) {
    xs.push(-1.0 + (2.0 * k) / (count - 1));
  }
  const ys = xs.map((x) => fmath.sin(fmath.PI * x));

  t.legend('target', "The network's curve");
  const plane = t.plane('fit', input.plane);
  const low = plane.yMin();
  const high = plane.yMax();
  for (let k = 0; k < count; k++) {
    plane.add(xs[k], ys[k]);
  }
  const bars = t.array('error signal per layer', zeros(depth));
  bars.pointer('nearest the input', 0);
  bars.pointer('nearest the output', depth - 1);
  const epochs = input.epochs;
  const chart = t.plot('loss', ['loss', 'fitted below this'], 'epoch', 'mean squared error');
  chart.add('fitted below this', 0, FITTED);
  chart.add('fitted below this', epochs, FITTED);
  t.set('wiring', wiring);
  t.set('rate', input.rate);
  const growth = forwardGrowth(net, xs);
  t.set('signal after the last layer, % of the first', growth);
  if (growth <= 2 && wiring === 'plain') {
    t.note('The signal has all but faded out by the last layer; the error signal fades the same way on its way back');
  } else if (growth >= 300 && wiring === 'residual') {
    t.note('Every layer adds to the signal it reads, so the signal grows from layer to layer, and so does the error coming back');
  } else if (wiring === 'residual+norm') {
    t.note('Every layer reads the signal rescaled to size 1, so what it adds does not grow with the signal');
  }

  const every = input.every;
  let firstLoss = 0.0;
  let lastLoss = 0.0;
  let silent = 0; // layers that no error signal entered at all in the last pass
  for (let epoch = 0; epoch <= epochs; epoch++) {
    const slopes = backward(net, xs, ys);
    if (!(slopes.loss <= LIMIT)) {
      t.set('epoch', epoch);
      t.note(`The loss has passed ${Math.trunc(LIMIT)} at epoch ${epoch}: the steps are throwing the weights further out each time`);
      return;
    }
    if (epoch === 0) {
      firstLoss = slopes.loss;
    }
    lastLoss = slopes.loss;
    silent = 0;
    for (const value of slopes.signal) {
      if (value === 0.0) {
        silent += 1;
      }
    }
    if (epoch % every === 0 || epoch === epochs) {
      t.set('epoch', epoch);
      t.set('loss x 1000', Math.trunc(slopes.loss * 1000.0 + 0.5));
      chart.add('loss', epoch, slopes.loss);
      showSignal(slopes.signal, bars);
      plane.path(
        'curve',
        xs.map((x): [number, number] => [x, clamp(net.predict(x), low, high)]),
        false,
        'target',
      );
    }
    if (epoch < epochs) {
      update(net, slopes, input.rate, input.momentum);
    }
  }

  if (lastLoss > 0.5 * firstLoss && bars.peek(0) <= STARVED) {
    t.note('The loss has hardly moved: almost no error signal reaches the early layers, so they never learn');
  } else if (lastLoss > 0.5 * firstLoss) {
    t.note('The loss has hardly moved in these epochs');
  } else if (lastLoss < FITTED && silent > 0 && wiring !== 'plain') {
    t.note(`The curve is fitted. Layers with every unit switched off (the empty bars): ${silent} of ${depth}. The skip connection carries the signal past them`);
  } else if (lastLoss < FITTED) {
    t.note('The curve is fitted');
  } else {
    t.note('The loss has fallen, but the curve is not fitted yet');
  }
}
