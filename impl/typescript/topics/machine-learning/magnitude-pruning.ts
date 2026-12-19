// Magnitude pruning and the lottery ticket: remove the smallest weights of a trained network, in rounds.
//
// A small network is trained on points of the plane. Each round removes the weights smallest in size until a
// given share of all the weights is gone, measures the network as it is, then retrains what is left. The lottery
// ticket check then takes the surviving connections (the mask) back to the start: once with the values they had
// before any training ("rewound"), once with fresh random values, and trains each from there.
import { Prng, fmath, type PlaneSpec, type TracedNet, type TracedPlane, type Tracer } from '#algoviz';

const PARTS = 3; // weights per hidden neuron: from x, from y, and to the output

/** A point and its class: [x, y, class]. */
type Point = [number, number, number];

/** The task: which points of the square from -1 to 1 are class 1. */
function label(rule: string, x: number, y: number): number {
  if (rule === 'band') {
    return -0.4 < x && x < 0.4 ? 1 : 0;
  }
  if (rule === 'circle') {
    return x * x + y * y < 0.45 ? 1 : 0;
  }
  return x > -0.2 && y > -0.2 ? 1 : 0; // "corner"
}

/** `count` points drawn evenly over the square, each with its class: [x, y, class]. */
function makePoints(prng: Prng, count: number, rule: string): Point[] {
  const points: Point[] = [];
  for (let k = 0; k < count; k++) {
    const x = prng.nextDouble() * 2.0 - 1.0;
    const y = prng.nextDouble() * 2.0 - 1.0;
    points.push([x, y, label(rule, x, y)]);
  }
  return points;
}

/** Two inputs, one hidden layer of tanh neurons, one sigmoid output.
 *
 * Weight k belongs to hidden neuron k // 3: part 0 comes from x, part 1 from y, part 2 goes to the output.
 * Biases are never pruned. */
class Network {
  readonly hiddenWeights: number[][];
  readonly hiddenBiases: number[];
  readonly outputWeights: number[];
  outputBias: number;

  constructor(hiddenWeights: number[][], hiddenBiases: number[], outputWeights: number[], outputBias: number) {
    this.hiddenWeights = hiddenWeights.map((w) => [w[0], w[1]]);
    this.hiddenBiases = [...hiddenBiases];
    this.outputWeights = [...outputWeights];
    this.outputBias = outputBias;
  }

  copy(): Network {
    return new Network(this.hiddenWeights, this.hiddenBiases, this.outputWeights, this.outputBias);
  }

  size(): number {
    return PARTS * this.hiddenBiases.length;
  }

  weight(k: number): number {
    const j = Math.floor(k / PARTS);
    return k % PARTS === 2 ? this.outputWeights[j] : this.hiddenWeights[j][k % PARTS];
  }

  setWeight(k: number, value: number): void {
    const j = Math.floor(k / PARTS);
    if (k % PARTS === 2) {
      this.outputWeights[j] = value;
    } else {
      this.hiddenWeights[j][k % PARTS] = value;
    }
  }

  hiddenOutputs(x: number, y: number): number[] {
    const outputs: number[] = [];
    for (let j = 0; j < this.hiddenBiases.length; j++) {
      const weights = this.hiddenWeights[j];
      outputs.push(fmath.tanh(this.hiddenBiases[j] + weights[0] * x + weights[1] * y));
    }
    return outputs;
  }

  /** The probability the network gives to class 1. */
  predict(x: number, y: number): number {
    const hidden = this.hiddenOutputs(x, y);
    let total = this.outputBias;
    for (let j = 0; j < hidden.length; j++) {
      total += this.outputWeights[j] * hidden[j];
    }
    return fmath.sigmoid(total);
  }
}

/** Weights drawn evenly from -1 to 1, biases at zero. */
function randomNetwork(hidden: number, prng: Prng): Network {
  const hiddenWeights: number[][] = [];
  for (let j = 0; j < hidden; j++) {
    const fromX = prng.nextDouble() * 2.0 - 1.0;
    const fromY = prng.nextDouble() * 2.0 - 1.0;
    hiddenWeights.push([fromX, fromY]);
  }
  const outputWeights: number[] = [];
  for (let j = 0; j < hidden; j++) {
    outputWeights.push(prng.nextDouble() * 2.0 - 1.0);
  }
  return new Network(hiddenWeights, new Array<number>(hidden).fill(0.0), outputWeights, 0.0);
}

/** Full-batch gradient descent on the mean cross-entropy. A removed weight stays at zero: it is never updated. */
function train(network: Network, alive: boolean[], points: Point[], epochs: number, rate: number): void {
  const hidden = network.hiddenBiases.length;
  for (let epoch = 0; epoch < epochs; epoch++) {
    const slopes = new Array<number>(network.size()).fill(0.0);
    const biasSlopes = new Array<number>(hidden).fill(0.0);
    let outputBiasSlope = 0.0;
    for (const [x, y, target] of points) {
      const values = network.hiddenOutputs(x, y);
      let total = network.outputBias;
      for (let j = 0; j < hidden; j++) {
        total += network.outputWeights[j] * values[j];
      }
      const error = fmath.sigmoid(total) - target;
      outputBiasSlope += error;
      for (let j = 0; j < hidden; j++) {
        slopes[PARTS * j + 2] += error * values[j];
        const back = error * network.outputWeights[j] * (1.0 - values[j] * values[j]);
        slopes[PARTS * j] += back * x;
        slopes[PARTS * j + 1] += back * y;
        biasSlopes[j] += back;
      }
    }
    const count = points.length;
    for (let k = 0; k < network.size(); k++) {
      if (alive[k]) {
        network.setWeight(k, network.weight(k) - (rate * slopes[k]) / count);
      }
    }
    for (let j = 0; j < hidden; j++) {
      network.hiddenBiases[j] -= (rate * biasSlopes[j]) / count;
    }
    network.outputBias -= (rate * outputBiasSlope) / count;
  }
}

/** The percentage of points the network puts in the right class. */
function accuracy(network: Network, points: Point[]): number {
  let right = 0;
  for (const [x, y, target] of points) {
    if ((network.predict(x, y) >= 0.5) === (target === 1.0)) {
      right += 1;
    }
  }
  return Math.floor((100 * right) / points.length);
}

/** Remove the smallest surviving weights (by size; the lower number first on a tie) until `keep` are left. */
function prune(network: Network, alive: boolean[], keep: number): number {
  const survivors: number[] = [];
  for (let k = 0; k < network.size(); k++) {
    if (alive[k]) {
      survivors.push(k);
    }
  }
  survivors.sort((a, b) => Math.abs(network.weight(a)) - Math.abs(network.weight(b)) || a - b);
  let removed = 0;
  for (const k of survivors.slice(0, survivors.length - keep)) {
    alive[k] = false;
    network.setWeight(k, 0.0);
    removed += 1;
  }
  return removed;
}

/** A copy of the network with the removed weights set to zero. */
function masked(network: Network, alive: boolean[]): Network {
  const copy = network.copy();
  for (let k = 0; k < copy.size(); k++) {
    if (!alive[k]) {
      copy.setWeight(k, 0.0);
    }
  }
  return copy;
}

/** Draw the weights (a removed one is a faint zero) and the network's output over the plane. */
function show(network: Network, view: TracedNet, plane: TracedPlane): void {
  view.setWeights(1, network.hiddenWeights, network.hiddenBiases);
  view.setWeights(2, [network.outputWeights], [network.outputBias]);
  plane.setField(21, 21, (x, y) => network.predict(x, y), false, 0.0, 1.0);
}

interface Input {
  seed: number;
  rule: string;
  train: number;
  test: number;
  hidden: number;
  epochs: number;
  rate: number;
  plane: PlaneSpec;
  rounds: number[];
  retrain: number;
}

export function run(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const rule = input.rule;
  const training = makePoints(prng, input.train, rule);
  const test = makePoints(prng, input.test, rule);
  const hidden = input.hidden;
  const epochs = input.epochs;
  const rate = input.rate;
  const network = randomNetwork(hidden, prng);
  const start = network.copy(); // the values every weight had before training, kept for rewinding
  const alive = new Array<boolean>(network.size()).fill(true);
  const total = network.size();

  t.legend('done', 'Rewound beats a fresh start');
  t.legend('rejected', 'No better than the commoner class');
  const view = t.net('network', [2, hidden, 1], ['x', 'y'], ['class 1']);
  const plane = t.plane('output', input.plane);
  for (const [x, y, target] of training) {
    plane.group(plane.add(x, y), Math.trunc(target));
  }
  const rounds = input.rounds;
  const rows = ['dense', ...rounds.map((share) => `${share}% removed`)];
  const table = t.table('rounds', rows, ['weights', 'pruned', 'retrained', 'rewound', 'fresh start']);
  const chart = t.plot('test accuracy', ['pruned', 'retrained', 'rewound', 'fresh start'], '% of weights removed', 'test accuracy %', {
    yRange: [0, 100],
  });
  let ones = 0;
  for (const point of test) {
    if (point[2] === 1.0) {
      ones += 1;
    }
  }
  const majority = Math.floor((100 * Math.max(ones, test.length - ones)) / test.length);
  chart.reference('always the commoner class', majority);

  train(network, alive, training, epochs, rate);
  const dense = accuracy(network, test);
  show(network, view, plane);
  table.set(0, 0, total);
  table.set(0, 1, dense);
  chart.reference('dense', dense);
  t.note(`The dense network after ${epochs} epochs: ${total} weights, ${dense}% right on ${test.length} test points`);

  let bestGap = 0;
  let bestRound = 0;
  let keep = total;
  for (let r = 0; r < rounds.length; r++) {
    const row = r + 1;
    const share = rounds[r];
    keep = total - Math.floor((total * share + 50) / 100);
    const removed = prune(network, alive, keep);
    t.set('weights left', keep);
    show(network, view, plane);
    const pruned = accuracy(network, test);
    table.set(row, 0, keep);
    table.set(row, 1, pruned);
    chart.add('pruned', share, pruned);
    t.note(`Remove the ${removed} smallest weights: ${keep} of ${total} are left, and without retraining ${pruned}% are right`);

    train(network, alive, training, input.retrain, rate);
    show(network, view, plane);
    const retrained = accuracy(network, test);
    table.set(row, 2, retrained);
    chart.add('retrained', share, retrained);

    // The lottery ticket check: the same mask, trained from the start.
    const ticket = masked(start, alive);
    view.setWeights(1, ticket.hiddenWeights, ticket.hiddenBiases);
    view.setWeights(2, [ticket.outputWeights], [ticket.outputBias]);
    train(ticket, alive, training, epochs, rate);
    show(ticket, view, plane);
    const rewound = accuracy(ticket, test);
    table.set(row, 3, rewound);
    chart.add('rewound', share, rewound);

    const fresh = masked(randomNetwork(hidden, prng), alive);
    view.setWeights(1, fresh.hiddenWeights, fresh.hiddenBiases);
    view.setWeights(2, [fresh.outputWeights], [fresh.outputBias]);
    train(fresh, alive, training, epochs, rate);
    show(fresh, view, plane);
    const restarted = accuracy(fresh, test);
    table.set(row, 4, restarted);
    chart.add('fresh start', share, restarted);
    if (rewound - restarted > bestGap) {
      bestGap = rewound - restarted;
      bestRound = row;
    }
    t.note(`Retrained, the pruned network gets ${retrained}%. The same ${keep} connections trained from the start: ${rewound}% with their original starting values, ${restarted}% with fresh ones`);
    show(network, view, plane);
  }

  if (bestGap >= 5) {
    table.mark(bestRound, 3, 'done');
    t.note(`At ${rows[bestRound]} the rewound ticket beats a fresh start by ${bestGap} points: here the starting values matter, not only which connections survive`);
  } else {
    t.note('Fresh starting values do as well as the rewound ones here: on this task the mask alone carries what was learnt');
  }
  const last = rounds.length;
  if (table.value(last, 2) <= majority + 2) {
    table.mark(last, 2, 'rejected');
    t.note(`With ${keep} weights left even retraining does no better than always answering the commoner class (${majority}%): too much was removed`);
  }
}
