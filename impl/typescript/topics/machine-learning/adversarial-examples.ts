// Adversarial examples: a small, well-aimed change to an input that flips a classifier's answer.
//
// A classifier is trained here on generated points (logistic regression, or a network with one hidden layer).
// Then one correctly classified point is moved by the fast gradient sign method: every coordinate changes by
// the same small amount, up or down according to the sign of the slope of the loss with respect to that
// coordinate. Steps of growing size are tried until the answer flips, and random steps of that size are
// tried for comparison.
import { Prng, fmath, type PlaneSpec, type TracedArray, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

interface DataSpec {
  kind: string;
  count: number;
  radius: number;
  shift: number;
  spread: number;
}

/** The training points and their classes (0 or 1).
 *
 * "blobs": the classes alternate; class 1 is centred at +shift in every coordinate and class 0 at -shift,
 * with Gaussian noise of the given spread. "ring": points spread evenly over a square; class 1 inside a circle. */
function makeData(prng: Prng, spec: DataSpec, dim: number): [number[][], number[]] {
  const points: number[][] = [];
  const labels: number[] = [];
  for (let k = 0; k < spec.count; k++) {
    if (spec.kind === 'ring') {
      const x = 2.0 * prng.nextDouble() - 1.0;
      const y = 2.0 * prng.nextDouble() - 1.0;
      points.push([x, y]);
      labels.push(x * x + y * y < spec.radius * spec.radius ? 1 : 0);
    } else {
      const label = k % 2;
      const centre = label === 1 ? spec.shift : -spec.shift;
      const point: number[] = [];
      for (let i = 0; i < dim; i++) {
        const bump = prng.nextGaussian();
        point.push(centre + spec.spread * bump);
      }
      points.push(point);
      labels.push(label);
    }
  }
  return [points, labels];
}

/** log(sigmoid(x)), arranged so that neither tail overflows. */
function logSigmoid(x: number): number {
  if (x >= 0.0) {
    return -fmath.log(1.0 + fmath.exp(-x));
  }
  return x - fmath.log(1.0 + fmath.exp(x));
}

/** What the attack needs of a classifier. */
interface Model {
  score(x: number[]): number;
  inputSlope(x: number[], label: number): number[];
  step(points: number[][], labels: number[], rate: number): void;
}

/** Logistic regression: score = w·x + b, and the probability of class 1 is sigmoid(score). */
class Logistic implements Model {
  readonly weights: number[];
  bias = 0.0;

  constructor(dim: number) {
    this.weights = new Array<number>(dim).fill(0.0);
  }

  score(x: number[]): number {
    let total = this.bias;
    for (let i = 0; i < x.length; i++) {
      total += this.weights[i] * x[i];
    }
    return total;
  }

  /** The slope of the loss with respect to each coordinate of the input: (p - label)·w. */
  inputSlope(x: number[], label: number): number[] {
    const error = fmath.sigmoid(this.score(x)) - label;
    return this.weights.map((w) => error * w);
  }

  /** One step of gradient descent on the mean loss over all the points. */
  step(points: number[][], labels: number[], rate: number): void {
    const slope = new Array<number>(this.weights.length).fill(0.0);
    let biasSlope = 0.0;
    for (let k = 0; k < points.length; k++) {
      const error = fmath.sigmoid(this.score(points[k])) - labels[k];
      for (let i = 0; i < slope.length; i++) {
        slope[i] += error * points[k][i];
      }
      biasSlope += error;
    }
    const count = points.length;
    for (let i = 0; i < slope.length; i++) {
      this.weights[i] -= (rate * slope[i]) / count;
    }
    this.bias -= (rate * biasSlope) / count;
  }
}

/** One hidden layer of tanh units: score = v·tanh(W·x + c) + b. */
class Network implements Model {
  readonly w: number[][] = [];
  readonly c: number[];
  readonly v: number[] = [];
  bias = 0.0;

  constructor(dim: number, hidden: number, prng: Prng) {
    for (let j = 0; j < hidden; j++) {
      const row: number[] = [];
      for (let i = 0; i < dim; i++) {
        row.push(prng.nextGaussian());
      }
      this.w.push(row);
    }
    this.c = new Array<number>(hidden).fill(0.0);
    for (let j = 0; j < hidden; j++) {
      this.v.push(prng.nextGaussian() * 0.5);
    }
  }

  hidden(x: number[]): number[] {
    const values: number[] = [];
    for (let j = 0; j < this.c.length; j++) {
      let total = this.c[j];
      for (let i = 0; i < x.length; i++) {
        total += this.w[j][i] * x[i];
      }
      values.push(fmath.tanh(total));
    }
    return values;
  }

  score(x: number[]): number {
    const h = this.hidden(x);
    let total = this.bias;
    for (let j = 0; j < h.length; j++) {
      total += this.v[j] * h[j];
    }
    return total;
  }

  /** Backpropagation carried one step further than training needs: down to the input itself. */
  inputSlope(x: number[], label: number): number[] {
    const h = this.hidden(x);
    let total = this.bias;
    for (let j = 0; j < h.length; j++) {
      total += this.v[j] * h[j];
    }
    const error = fmath.sigmoid(total) - label;
    const slope = new Array<number>(x.length).fill(0.0);
    for (let j = 0; j < h.length; j++) {
      const back = error * this.v[j] * (1.0 - h[j] * h[j]);
      for (let i = 0; i < x.length; i++) {
        slope[i] += back * this.w[j][i];
      }
    }
    return slope;
  }

  /** One step of gradient descent on the mean loss over all the points. */
  step(points: number[][], labels: number[], rate: number): void {
    const hidden = this.c.length;
    const dim = points[0].length;
    const wSlope: number[][] = [];
    for (let j = 0; j < hidden; j++) {
      wSlope.push(new Array<number>(dim).fill(0.0));
    }
    const cSlope = new Array<number>(hidden).fill(0.0);
    const vSlope = new Array<number>(hidden).fill(0.0);
    let biasSlope = 0.0;
    for (let k = 0; k < points.length; k++) {
      const h = this.hidden(points[k]);
      let total = this.bias;
      for (let j = 0; j < hidden; j++) {
        total += this.v[j] * h[j];
      }
      const error = fmath.sigmoid(total) - labels[k];
      biasSlope += error;
      for (let j = 0; j < hidden; j++) {
        vSlope[j] += error * h[j];
        const back = error * this.v[j] * (1.0 - h[j] * h[j]);
        cSlope[j] += back;
        for (let i = 0; i < dim; i++) {
          wSlope[j][i] += back * points[k][i];
        }
      }
    }
    const count = points.length;
    for (let j = 0; j < hidden; j++) {
      this.v[j] -= (rate * vSlope[j]) / count;
      this.c[j] -= (rate * cSlope[j]) / count;
      for (let i = 0; i < dim; i++) {
        this.w[j][i] -= (rate * wSlope[j][i]) / count;
      }
    }
    this.bias -= (rate * biasSlope) / count;
  }
}

/** The mean of -log(probability given to the true class). */
function meanLoss(model: Model, points: number[][], labels: number[]): number {
  let total = 0.0;
  for (let k = 0; k < points.length; k++) {
    const score = model.score(points[k]);
    total -= labels[k] === 1 ? logSigmoid(score) : logSigmoid(-score);
  }
  return total / points.length;
}

function predicts(model: Model, x: number[]): number {
  return model.score(x) > 0.0 ? 1 : 0;
}

/** The probability the model gives to the point's true class, as a whole percentage. */
function trueClassPercent(model: Model, x: number[], label: number): number {
  const score = model.score(x);
  return Math.trunc(fmath.sigmoid(label === 1 ? score : -score) * 100.0 + 0.5);
}

/** A correctly classified point: the one nearest the boundary, the surest one, or the one in the middle.
 *
 * Points are ranked by how far their score is from 0, ties going to the earlier point. Returns -1 if the
 * model gets every point wrong. */
function pickPoint(model: Model, points: number[][], labels: number[], rule: string): number {
  const ranked: number[] = [];
  for (let k = 0; k < points.length; k++) {
    if (predicts(model, points[k]) === labels[k]) {
      ranked.push(k);
    }
  }
  for (let a = 1; a < ranked.length; a++) {
    let b = a;
    while (b > 0 && Math.abs(model.score(points[ranked[b]])) < Math.abs(model.score(points[ranked[b - 1]]))) {
      [ranked[b], ranked[b - 1]] = [ranked[b - 1], ranked[b]];
      b -= 1;
    }
  }
  if (ranked.length === 0) {
    return -1;
  }
  if (rule === 'nearest') {
    return ranked[0];
  }
  if (rule === 'surest') {
    return ranked[ranked.length - 1];
  }
  return ranked[Math.floor(ranked.length / 2)];
}

function sign(x: number): number {
  return x > 0.0 ? 1.0 : x < 0.0 ? -1.0 : 0.0;
}

/** The point with every coordinate changed by `size` in its given direction (+1, -1 or 0). */
function moved(x: number[], directions: number[], size: number): number[] {
  return x.map((value, i) => value + size * directions[i]);
}

/** Up or down for each coordinate, by coin flip. */
function randomSigns(prng: Prng, dim: number): number[] {
  const signs: number[] = [];
  for (let i = 0; i < dim; i++) {
    signs.push(prng.nextInt(2) === 1 ? 1.0 : -1.0);
  }
  return signs;
}

/** Where the line w·x + b = 0 crosses the edges of the picture: two points, unless it misses the picture. */
function boundaryLine(model: Logistic, plane: TracedPlane): [number, number][] {
  const wx = model.weights[0];
  const wy = model.weights[1];
  const ends: [number, number][] = [];
  if (wy !== 0.0) {
    for (const x of [plane.xMin(), plane.xMax()]) {
      const y = -(model.bias + wx * x) / wy;
      if (plane.yMin() <= y && y <= plane.yMax()) {
        ends.push([x, y]);
      }
    }
  }
  if (wx !== 0.0) {
    for (const y of [plane.yMin(), plane.yMax()]) {
      const x = -(model.bias + wy * y) / wx;
      if (plane.xMin() < x && x < plane.xMax()) {
        ends.push([x, y]);
      }
    }
  }
  return ends.slice(0, 2);
}

/** A value in hundredths, rounded half away from zero, so that it can be drawn as a bar. */
function hundredths(x: number): number {
  const scaled = x * 100.0;
  return scaled >= 0.0 ? Math.trunc(scaled + 0.5) : -Math.trunc(-scaled + 0.5);
}

function attackRow(table: TracedGrid, label: string, size: number, percent: number, flipped: boolean): void {
  const row = table.addRow(label);
  table.setReal(row, 0, size);
  table.set(row, 1, percent);
  table.setText(row, 2, flipped ? 'yes' : 'no');
  if (flipped) {
    table.mark(row, 2, 'target');
  }
}

interface Input {
  dim: number;
  seed: number;
  data: DataSpec;
  hidden: number;
  model: string;
  plane: PlaneSpec;
  epochs: number;
  every: number;
  rate: number;
  pick: string;
  sizes: number[];
  random: number;
}

export function run(input: Input, t: Tracer): void {
  const dim = input.dim;
  const prng = new Prng(input.seed);
  const [points, labels] = makeData(prng, input.data, dim);
  const logistic = input.model === 'network' ? null : new Logistic(dim);
  const model: Model = logistic ?? new Network(dim, input.hidden, prng);
  t.legend('target', 'Flipped');
  t.legend('pivot', 'The point attacked');
  t.legend('done', 'Gradient-sign step');
  t.legend('visited', 'Random step');

  const flat = dim === 2; // two inputs can be drawn as a picture; more are drawn as bars
  const plane = flat ? t.plane('points', input.plane) : null;
  const dots: number[] = [];
  if (plane !== null) {
    for (let k = 0; k < points.length; k++) {
      dots.push(plane.add(points[k][0], points[k][1], null, labels[k] === 1 ? 'diamond' : 'dot'));
    }
  }
  const chart = t.plot('loss', ['loss'], 'epoch', 'training loss');
  chart.add('loss', 0, meanLoss(model, points, labels));
  for (let epoch = 1; epoch <= input.epochs; epoch++) {
    model.step(points, labels, input.rate);
    if (epoch % input.every === 0 || epoch === input.epochs) {
      chart.add('loss', epoch, meanLoss(model, points, labels));
    }
  }
  let right = 0;
  for (let k = 0; k < points.length; k++) {
    if (predicts(model, points[k]) === labels[k]) {
      right += 1;
    }
  }
  t.set('training accuracy %', Math.trunc((right * 100.0) / points.length + 0.5));
  if (plane !== null) {
    plane.setField(33, 33, (x, y) => fmath.sigmoid(model.score([x, y])));
    if (logistic !== null) {
      const ends = boundaryLine(logistic, plane);
      if (ends.length === 2) {
        plane.path('boundary', ends);
      }
    }
  }

  const target = pickPoint(model, points, labels, input.pick);
  if (target < 0) {
    t.note('The classifier gets every point wrong: there is no correct answer to flip');
    return;
  }
  const x = points[target];
  const label = labels[target];
  const slope = model.inputSlope(x, label);
  const directions = slope.map(sign);
  const table = t.table('attack', [], ['step size', 'true class %', 'flipped']);
  const before = trueClassPercent(model, x, label);
  t.set('true class % before', before);
  let inputs: TracedArray | null = null;
  if (plane !== null) {
    plane.mark(dots[target], 'pivot');
    t.note(`The point attacked is a class ${label} point the classifier gives ${before}% to; the loss rises fastest along the gradient's signs`);
  } else {
    inputs = t.array('input x 100', x.map(hundredths));
    t.note(`A class ${label} point with ${dim} inputs, given ${before}%; each bar is one input, in hundredths`);
  }

  // Try steps of growing size along the signs of the gradient until the answer flips.
  let found = 0.0;
  let foundHundredths = 0; // the step size as a whole number of hundredths, for the notes
  let mark = -1;
  for (const step of input.sizes) {
    const size = step / 100.0;
    const there = moved(x, directions, size);
    const flipped = predicts(model, there) !== label;
    attackRow(table, 'sign step', size, trueClassPercent(model, there, label), flipped);
    if (plane !== null) {
      if (mark < 0) {
        mark = plane.add(there[0], there[1], 'moved', label === 1 ? 'diamond' : 'dot');
      } else {
        plane.move(mark, there[0], there[1]);
      }
      plane.path(
        'sign step',
        [
          [x[0], x[1]],
          [there[0], there[1]],
        ],
        false,
        'done',
      );
    }
    if (flipped) {
      found = size;
      foundHundredths = step;
      if (plane !== null) {
        plane.mark(mark, 'target');
      }
      break;
    }
  }
  if (foundHundredths === 0) {
    t.note('None of these step sizes flips the answer: this point is too far from the boundary for them');
    return;
  }
  t.set('smallest step that flips', found);

  let walk: TracedPlot | null = null;
  if (inputs !== null) {
    // Change the inputs one at a time and watch the score: every change pushes it the same way.
    walk = t.plot('score', ['sign step', 'random step'], 'inputs changed', 'score (below 0 is class 0)');
    const current = [...x];
    walk.add('sign step', 0, model.score(current));
    for (let i = 0; i < dim; i++) {
      current[i] = x[i] + found * directions[i];
      inputs.set(i, hundredths(current[i]));
      walk.add('sign step', i + 1, model.score(current));
    }
  }

  const tries = input.random;
  let flips = 0;
  for (let k = 0; k < tries; k++) {
    const signs = randomSigns(prng, dim);
    const there = moved(x, signs, found);
    const flipped = predicts(model, there) !== label;
    if (flipped) {
      flips += 1;
    }
    if (plane !== null) {
      attackRow(table, `random ${k + 1}`, found, trueClassPercent(model, there, label), flipped);
      plane.path(
        `random ${k + 1}`,
        [
          [x[0], x[1]],
          [there[0], there[1]],
        ],
        false,
        'visited',
      );
    } else if (k === 0 && walk !== null) {
      const current = [...x];
      walk.add('random step', 0, model.score(current));
      for (let i = 0; i < dim; i++) {
        current[i] = there[i];
        walk.add('random step', i + 1, model.score(current));
      }
    }
  }
  if (tries > 0) {
    t.set('random steps tried', tries);
    t.set('random steps that flipped', flips);
  }
  if (!flat && tries > 0) {
    t.note(`Each input moved by ${foundHundredths} hundredths; all ${dim} changes push the score the same way and add up. Of ${tries} random steps of the same size, ${flips} flipped the answer`);
  } else if (!flat) {
    t.note(`Each input moved by ${foundHundredths} hundredths; all ${dim} changes push the score the same way and add up`);
  } else if (tries > 0 && flips === 0) {
    t.note(`None of ${tries} random steps of the same size flips the answer, though with only two coordinates about one in four would by chance`);
  } else if (tries > 0) {
    t.note(`${tries - flips} of ${tries} random steps of the same size leave the answer alone; with only two coordinates, one random choice of signs in four is the gradient's own`);
  } else {
    t.note(`A step of ${foundHundredths} hundredths per coordinate is enough to carry the point across the boundary`);
  }
}
