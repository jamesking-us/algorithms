// Model merging and task vectors: combine two fine-tuned copies of one model by doing arithmetic on their weights.
//
// A small network with two outputs ("heads", one per task) is first trained on a general task: the base. One copy
// is fine-tuned on task A, which trains head A and the shared hidden layer; another copy on task B. A task vector is
// what fine-tuning added: fine-tuned weights minus base weights. Merging adds both task vectors to the base, scaled
// by one number; scaling by one half is the plain average of the two copies. Without a shared base there are no task
// vectors, and the plain average of two separately trained networks is tried instead.
import { Prng, fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

/** The tasks: which points of the square from -1 to 1 are class 1. */
function label(rule: string, x: number, y: number): number {
  if (rule === 'band') {
    return -0.4 < x && x < 0.4 ? 1 : 0;
  }
  if (rule === 'stripe') {
    return -0.4 < y && y < 0.4 ? 1 : 0;
  }
  if (rule === 'circle') {
    return x * x + y * y < 0.45 ? 1 : 0;
  }
  if (rule === 'cross') {
    return x * y > 0.0 ? 1 : 0;
  }
  return x > -0.2 && y > -0.2 ? 1 : 0; // "corner"
}

function makePoints(prng: Prng, count: number): number[][] {
  const points: number[][] = [];
  for (let k = 0; k < count; k++) {
    const x = prng.nextDouble() * 2.0 - 1.0;
    const y = prng.nextDouble() * 2.0 - 1.0;
    points.push([x, y]);
  }
  return points;
}

/** Two inputs, `hidden` tanh neurons, two sigmoid outputs. All the weights are kept in one flat list, in order:
 * the hidden weights (from x, from y) for each neuron, the hidden biases, head 0's weights, head 1's weights, and
 * the two head biases. Merging is arithmetic on such lists. */
class Model {
  readonly hidden: number;
  readonly weights: number[];

  constructor(hidden: number, weights: number[]) {
    this.hidden = hidden;
    this.weights = weights;
  }

  /** Where the weight from hidden neuron j to a head is kept. */
  headWeight(head: number, j: number): number {
    return 3 * this.hidden + head * this.hidden + j;
  }

  headBias(head: number): number {
    return 5 * this.hidden + head;
  }

  hiddenOutputs(x: number, y: number): number[] {
    const w = this.weights;
    const values: number[] = [];
    for (let j = 0; j < this.hidden; j++) {
      values.push(fmath.tanh(w[2 * this.hidden + j] + w[2 * j] * x + w[2 * j + 1] * y));
    }
    return values;
  }

  /** The probability a head gives to class 1. */
  output(head: number, x: number, y: number): number {
    const values = this.hiddenOutputs(x, y);
    let total = this.weights[this.headBias(head)];
    for (let j = 0; j < this.hidden; j++) {
      total += this.weights[this.headWeight(head, j)] * values[j];
    }
    return fmath.sigmoid(total);
  }
}

/** Weights drawn evenly from -scale to scale, biases at zero. */
function randomModel(hidden: number, scale: number, prng: Prng): Model {
  const weights = new Array<number>(5 * hidden + 2).fill(0.0);
  for (let k = 0; k < 2 * hidden; k++) {
    weights[k] = (prng.nextDouble() * 2.0 - 1.0) * scale;
  }
  for (let k = 3 * hidden; k < 5 * hidden; k++) {
    weights[k] = (prng.nextDouble() * 2.0 - 1.0) * scale;
  }
  return new Model(hidden, weights);
}

/** A copy trained by full-batch gradient descent on the cross-entropy of the heads listed. A head not listed is
 * not trained, but it still sees the hidden layer change under it. */
function trained(model: Model, points: number[][], rules: string[], heads: number[], epochs: number, rate: number): Model {
  const copy = new Model(model.hidden, [...model.weights]);
  const h = copy.hidden;
  const w = copy.weights;
  for (let epoch = 0; epoch < epochs; epoch++) {
    const slopes = new Array<number>(w.length).fill(0.0);
    for (const [x, y] of points) {
      const values = copy.hiddenOutputs(x, y);
      const back = new Array<number>(h).fill(0.0);
      for (const head of heads) {
        let total = w[copy.headBias(head)];
        for (let j = 0; j < h; j++) {
          total += w[copy.headWeight(head, j)] * values[j];
        }
        const error = fmath.sigmoid(total) - label(rules[head], x, y);
        slopes[copy.headBias(head)] += error;
        for (let j = 0; j < h; j++) {
          slopes[copy.headWeight(head, j)] += error * values[j];
          back[j] += error * w[copy.headWeight(head, j)];
        }
      }
      for (let j = 0; j < h; j++) {
        const signal = back[j] * (1.0 - values[j] * values[j]);
        slopes[2 * j] += signal * x;
        slopes[2 * j + 1] += signal * y;
        slopes[2 * h + j] += signal;
      }
    }
    for (let k = 0; k < w.length; k++) {
      w[k] -= (rate * slopes[k]) / points.length;
    }
  }
  return copy;
}

function accuracy(model: Model, head: number, rule: string, points: number[][]): number {
  let right = 0;
  for (const [x, y] of points) {
    if ((model.output(head, x, y) >= 0.5) === (label(rule, x, y) === 1)) {
      right += 1;
    }
  }
  return Math.floor((100 * right) / points.length);
}

/** base + scale · ((a - base) + (b - base)): both task vectors added to the base. */
function combined(base: Model, a: Model, b: Model, scale: number): Model {
  const weights: number[] = [];
  for (let k = 0; k < base.weights.length; k++) {
    weights.push(base.weights[k] + scale * (a.weights[k] - base.weights[k] + (b.weights[k] - base.weights[k])));
  }
  return new Model(base.hidden, weights);
}

function averaged(a: Model, b: Model): Model {
  return new Model(
    a.hidden,
    a.weights.map((value, k) => (value + b.weights[k]) / 2.0),
  );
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

/** A non-negative number as text with two decimals, the same in every language. */
function twoPlaces(x: number): string {
  const hundredths = Math.trunc(x * 100.0 + 0.5);
  return `${Math.floor(hundredths / 100)}.${Math.floor(hundredths / 10) % 10}${hundredths % 10}`;
}

/** The cosine of the angle between the two task vectors: 0 when they change unrelated weights. */
function cosine(base: Model, a: Model, b: Model): number {
  let dot = 0.0;
  let lengthA = 0.0;
  let lengthB = 0.0;
  for (let k = 0; k < base.weights.length; k++) {
    const da = a.weights[k] - base.weights[k];
    const db = b.weights[k] - base.weights[k];
    dot += da * db;
    lengthA += da * da;
    lengthB += db * db;
  }
  if (lengthA === 0.0 || lengthB === 0.0) {
    return 0.0;
  }
  return dot / (squareRoot(lengthA) * squareRoot(lengthB));
}

/** The table of models and the two planes, each showing one head's output over the square. */
class Board {
  private readonly tasks: string[];
  private readonly test: number[][];
  readonly table: TracedGrid;
  private readonly planes: TracedPlane[] = [];

  constructor(t: Tracer, rows: string[], tasks: string[], training: number[][], test: number[][], spec: PlaneSpec) {
    this.tasks = tasks;
    this.test = test;
    this.table = t.table('models', rows, [`task A (${tasks[0]}) %`, `task B (${tasks[1]}) %`]);
    for (let head = 0; head < 2; head++) {
      const plane = t.plane(`task ${'AB'[head]}: ${tasks[head]}`, spec);
      for (const [x, y] of training) {
        plane.group(plane.add(x, y), label(tasks[head], x, y));
      }
      this.planes.push(plane);
    }
  }

  /** Draw both heads' outputs and fill the model's row with its test accuracy on each task. */
  show(model: Model, row: number): number[] {
    const scores: number[] = [];
    for (let head = 0; head < 2; head++) {
      this.planes[head].setField(21, 21, (x, y) => model.output(head, x, y), false, 0.0, 1.0);
      const score = accuracy(model, head, this.tasks[head], this.test);
      this.table.set(row, head, score);
      scores.push(score);
    }
    return scores;
  }
}

interface Input {
  seed: number;
  train: number;
  test: number;
  hidden: number;
  scale: number;
  rate: number;
  pretrain: string[];
  tasks: string[];
  shared_base: boolean;
  plane: PlaneSpec;
  pretrain_epochs: number;
  tune_epochs: number;
  scales: number[];
}

export function run(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const training = makePoints(prng, input.train);
  const test = makePoints(prng, input.test);
  const hidden = input.hidden;
  const scale = input.scale;
  const rate = input.rate;
  const general = input.pretrain;
  const tasks = input.tasks;
  const shared = input.shared_base;
  t.legend('done', 'Merged model');
  t.legend('rejected', 'Merge failed');

  if (!shared) {
    const rows = ['start 1, general', 'start 2, general', '1 tuned on A', '2 tuned on B', 'average'];
    const board = new Board(t, rows, tasks, training, test, input.plane);
    const first = trained(randomModel(hidden, scale, prng), training, general, [0, 1], input.pretrain_epochs, rate);
    board.show(first, 0);
    const second = trained(randomModel(hidden, scale, prng), training, general, [0, 1], input.pretrain_epochs, rate);
    board.show(second, 1);
    t.note(`Two networks trained on the same general task (${general[0]} and ${general[1]}) from different random starts`);
    const tunedA = trained(first, training, tasks, [0], input.tune_epochs, rate);
    const bestA = board.show(tunedA, 2)[0];
    const tunedB = trained(second, training, tasks, [1], input.tune_epochs, rate);
    const bestB = board.show(tunedB, 3)[1];
    const merged = board.show(averaged(tunedA, tunedB), 4);
    if (merged[0] < bestA - 10) {
      board.table.mark(4, 0, 'rejected');
    }
    if (merged[1] < bestB - 10) {
      board.table.mark(4, 1, 'rejected');
    }
    t.note(`Averaging their weights gives ${merged[0]}% on task A and ${merged[1]}% on task B, against ${bestA}% and ${bestB}% for the two tuned networks: hidden neuron 3 of one network has nothing to do with neuron 3 of the other, so their average is neither`);
    return;
  }

  const rows = ['base', 'tuned on A', 'tuned on B', 'average', 'task arithmetic'];
  const board = new Board(t, rows, tasks, training, test, input.plane);
  const base = trained(randomModel(hidden, scale, prng), training, general, [0, 1], input.pretrain_epochs, rate);
  board.show(base, 0);
  t.note(`The base: both heads trained on a general task (${general[0]} and ${general[1]}) for ${input.pretrain_epochs} epochs`);
  const tunedA = trained(base, training, tasks, [0], input.tune_epochs, rate);
  const bestA = board.show(tunedA, 1)[0];
  t.note(`A copy fine-tuned on task A only (${tasks[0]}): ${bestA}% on it`);
  const tunedB = trained(base, training, tasks, [1], input.tune_epochs, rate);
  const bestB = board.show(tunedB, 2)[1];
  t.note(`Another copy fine-tuned on task B only (${tasks[1]}): ${bestB}% on it`);
  t.set('cosine of task vectors', cosine(base, tunedA, tunedB));

  const chart = t.plot('scaled task vectors', ['task A', 'task B'], 'scale', 'test accuracy %', { yRange: [0, 100] });
  chart.reference('tuned on A', bestA);
  chart.reference('tuned on B', bestB);
  // The scale is chosen by accuracy on the training points; the test points are kept for judging the result.
  let chosen = 0.0;
  let chosenFit = -1;
  for (const scaling of input.scales) {
    const model = combined(base, tunedA, tunedB, scaling);
    chart.add('task A', scaling, accuracy(model, 0, tasks[0], test));
    chart.add('task B', scaling, accuracy(model, 1, tasks[1], test));
    const fit = accuracy(model, 0, tasks[0], training) + accuracy(model, 1, tasks[1], training);
    if (fit > chosenFit) {
      chosenFit = fit;
      chosen = scaling;
    }
  }
  const average = board.show(combined(base, tunedA, tunedB, 0.5), 3);
  t.note(`The average of the two copies is the base plus half of each task vector: ${average[0]}% and ${average[1]}%`);
  t.set('chosen scale', chosen);
  const merged = board.show(combined(base, tunedA, tunedB, chosen), 4);
  const worst = Math.min(merged[0] - bestA, merged[1] - bestB);
  for (let head = 0; head < 2; head++) {
    board.table.mark(4, head, worst >= -5 ? 'done' : 'rejected');
  }
  if (worst >= -5) {
    t.note(`Base + ${twoPlaces(chosen)} x (both task vectors), the scale picked on the training points: ${merged[0]}% and ${merged[1]}%, within 5 points of each fine-tuned copy on its own task, in one set of weights`);
  } else {
    t.note(`Base + ${twoPlaces(chosen)} x (both task vectors): ${merged[0]}% and ${merged[1]}%. Both tasks pull on the same hidden neurons, and the merge costs up to ${-worst} points against the fine-tuned copies`);
  }
}
