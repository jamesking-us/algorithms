// Sparse autoencoder: find the features hidden in a layer's activations by learning a wider, sparser code for them.
//
// The activations here are made the way `machine-learning/superposition` stores them: five features, rarely on
// together, each written along its own fixed direction of a plane. The autoencoder sees only the 2-d points. It
// has more hidden units than the plane has dimensions, f = ReLU(E·x + b), and rebuilds x' = D·f. Training
// minimises the squared error plus `penalty` times the sum of the units' outputs (an L1 penalty), with every
// column of D kept one unit long. With the right penalty the columns of D turn to the hidden directions.
import { Prng, fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

const RADIUS = 0.6; // a unit's dot is drawn this far along its direction, inside the ring of feature labels
const MATCH = 0.99; // a unit within about 8 degrees of a feature's direction (cosine 0.99) has found it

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

/** A unit vector for each angle, given in degrees. */
function featureDirections(angles: number[]): number[][] {
  const directions: number[][] = [];
  for (const degrees of angles) {
    const turn = (degrees * fmath.PI) / 180.0;
    directions.push([fmath.cos(turn), fmath.sin(turn)]);
  }
  return directions;
}

/** Each feature is off with probability `sparsity`, otherwise uniform in [0, 1); the point is their weighted sum. */
function makeActivations(prng: Prng, count: number, directions: number[][], sparsity: number): number[][] {
  const points: number[][] = [];
  for (let k = 0; k < count; k++) {
    let x = 0.0;
    let y = 0.0;
    for (const direction of directions) {
      const value = prng.nextDouble();
      const keep = prng.nextDouble();
      if (keep >= sparsity) {
        x += value * direction[0];
        y += value * direction[1];
      }
    }
    points.push([x, y]);
  }
  return points;
}

/** `units` hidden ReLU units between two numbers in and two numbers out. */
class Autoencoder {
  readonly decoder: number[][] = []; // one direction per unit, kept one unit long
  readonly encoder: number[][];
  readonly bias: number[];

  constructor(units: number, prng: Prng) {
    for (let j = 0; j < units; j++) {
      const x = prng.nextGaussian();
      const y = prng.nextGaussian();
      const length = squareRoot(x * x + y * y);
      this.decoder.push(length > 0.0 ? [x / length, y / length] : [1.0, 0.0]);
    }
    // Each unit starts by reading along the direction it writes.
    this.encoder = this.decoder.map((d) => [d[0], d[1]]);
    this.bias = new Array<number>(units).fill(0.0);
  }

  /** f = ReLU(E·x + b): how strongly each unit fires on this point. */
  encode(point: number[]): number[] {
    const code: number[] = [];
    for (let j = 0; j < this.bias.length; j++) {
      const total = this.bias[j] + this.encoder[j][0] * point[0] + this.encoder[j][1] * point[1];
      code.push(total > 0.0 ? total : 0.0);
    }
    return code;
  }

  /** x' = D·f: every firing unit adds its direction, scaled by how strongly it fires. */
  decode(code: number[]): number[] {
    let x = 0.0;
    let y = 0.0;
    for (let j = 0; j < code.length; j++) {
      x += code[j] * this.decoder[j][0];
      y += code[j] * this.decoder[j][1];
    }
    return [x, y];
  }

  /** One step of gradient descent on squared error + penalty · (sum of the code), over all the points. */
  step(points: number[][], penalty: number, rate: number): void {
    const units = this.bias.length;
    const encoderSlope: number[][] = [];
    const decoderSlope: number[][] = [];
    for (let j = 0; j < units; j++) {
      encoderSlope.push([0.0, 0.0]);
      decoderSlope.push([0.0, 0.0]);
    }
    const biasSlope = new Array<number>(units).fill(0.0);
    for (const point of points) {
      const code = this.encode(point);
      const rebuilt = this.decode(code);
      const errorX = 2.0 * (rebuilt[0] - point[0]);
      const errorY = 2.0 * (rebuilt[1] - point[1]);
      for (let j = 0; j < units; j++) {
        if (code[j] > 0.0) {
          decoderSlope[j][0] += errorX * code[j];
          decoderSlope[j][1] += errorY * code[j];
          // The penalty pulls every firing unit down by the same amount, however strongly it fires.
          const back = errorX * this.decoder[j][0] + errorY * this.decoder[j][1] + penalty;
          encoderSlope[j][0] += back * point[0];
          encoderSlope[j][1] += back * point[1];
          biasSlope[j] += back;
        }
      }
    }
    const count = points.length;
    for (let j = 0; j < units; j++) {
      this.encoder[j][0] -= (rate * encoderSlope[j][0]) / count;
      this.encoder[j][1] -= (rate * encoderSlope[j][1]) / count;
      this.bias[j] -= (rate * biasSlope[j]) / count;
      const x = this.decoder[j][0] - (rate * decoderSlope[j][0]) / count;
      const y = this.decoder[j][1] - (rate * decoderSlope[j][1]) / count;
      // Without this a unit could dodge the penalty by firing weakly and writing with a long direction.
      const length = squareRoot(x * x + y * y);
      if (length > 0.0) {
        this.decoder[j] = [x / length, y / length];
      }
    }
  }
}

/** What the autoencoder does on the points: how well it rebuilds them and how many units it uses. */
class Measures {
  readonly fired: number[]; // the number of points each unit fires on
  readonly error: number; // mean squared distance between a point and its rebuilt copy
  readonly active: number; // mean number of units firing on a point

  constructor(model: Autoencoder, points: number[][]) {
    const units = model.bias.length;
    this.fired = new Array<number>(units).fill(0);
    let error = 0.0;
    let active = 0;
    for (const point of points) {
      const code = model.encode(point);
      const rebuilt = model.decode(code);
      error += (rebuilt[0] - point[0]) * (rebuilt[0] - point[0]) + (rebuilt[1] - point[1]) * (rebuilt[1] - point[1]);
      for (let j = 0; j < units; j++) {
        if (code[j] > 0.0) {
          this.fired[j] += 1;
          active += 1;
        }
      }
    }
    this.error = error / points.length;
    this.active = active / points.length;
  }
}

/** The feature whose direction is closest to this unit's (the largest cosine; the first one on a tie). */
function nearestFeature(direction: number[], features: number[][]): number {
  let best = 0;
  for (let i = 1; i < features.length; i++) {
    if (cosine(direction, features[i]) > cosine(direction, features[best])) {
      best = i;
    }
  }
  return best;
}

/** The cosine of the angle between two unit vectors. */
function cosine(a: number[], b: number[]): number {
  return a[0] * b[0] + a[1] * b[1];
}

/** A share as a whole percentage, rounded half away from zero. */
function percent(share: number): number {
  const scaled = share * 100.0;
  return scaled >= 0.0 ? Math.trunc(scaled + 0.5) : -Math.trunc(-scaled + 0.5);
}

/** Most of the movement is early: show every `every` epochs for the first ten times, then a tenth as often. */
function isShown(epoch: number, every: number, epochs: number): boolean {
  if (epoch === epochs) {
    return true;
  }
  if (epoch <= 10 * every) {
    return epoch % every === 0;
  }
  return epoch % (10 * every) === 0;
}

/** Move each unit's dot to where its direction points now. */
function draw(model: Autoencoder, plane: TracedPlane, dots: number[]): void {
  for (let j = 0; j < dots.length; j++) {
    plane.move(dots[j], RADIUS * model.decoder[j][0], RADIUS * model.decoder[j][1]);
  }
}

/** Fill the table of units; return how many features were found and how many units never fire. */
function report(
  model: Autoencoder,
  measures: Measures,
  features: number[][],
  names: string[],
  count: number,
  table: TracedGrid,
  plane: TracedPlane,
  dots: number[],
): [number, number] {
  const found = new Array<boolean>(features.length).fill(false);
  let dead = 0;
  for (let j = 0; j < dots.length; j++) {
    const nearest = nearestFeature(model.decoder[j], features);
    const closeness = cosine(model.decoder[j], features[nearest]);
    table.setText(j, 0, names[nearest]);
    table.set(j, 1, percent(closeness));
    table.set(j, 2, percent(measures.fired[j] / count));
    if (measures.fired[j] === 0) {
      dead += 1;
      table.mark(j, 2, 'target');
      plane.mark(dots[j], 'target');
    } else if (closeness >= MATCH) {
      found[nearest] = true;
      table.mark(j, 0, 'done');
      plane.mark(dots[j], 'done');
    }
  }
  return [found.filter((hit) => hit).length, dead];
}

interface Input {
  names: string[];
  angles: number[];
  units: number;
  penalty: number;
  seed: number;
  examples: number;
  sparsity: number;
  plane: PlaneSpec;
  epochs: number;
  every: number;
  rate: number;
}

export function run(input: Input, t: Tracer): void {
  const names = input.names;
  const features = featureDirections(input.angles);
  const units = input.units;
  const penalty = input.penalty;
  const prng = new Prng(input.seed);
  const points = makeActivations(prng, input.examples, features, input.sparsity);
  const model = new Autoencoder(units, prng);
  t.legend('done', "On a feature's direction");
  t.legend('target', 'Dead unit');

  const plane = t.plane('directions', input.plane);
  for (let i = 0; i < features.length; i++) {
    plane.add(features[i][0], features[i][1], names[i], 'diamond');
    plane.path(names[i], [
      [0.0, 0.0],
      [features[i][0], features[i][1]],
    ]);
  }
  const dots: number[] = [];
  for (let j = 0; j < units; j++) {
    dots.push(plane.add(RADIUS * model.decoder[j][0], RADIUS * model.decoder[j][1], `u${j + 1}`));
  }
  const errorChart = t.plot('error', ['error'], 'epoch', 'reconstruction error');
  const activeChart = t.plot('active', ['active'], 'epoch', 'units firing per point');
  t.set('penalty', penalty);
  t.set('epoch', 0);
  let measures = new Measures(model, points);
  errorChart.add('error', 0, measures.error);
  activeChart.add('active', 0, measures.active);

  const epochs = input.epochs;
  const every = input.every;
  for (let epoch = 1; epoch <= epochs; epoch++) {
    model.step(points, penalty, input.rate);
    if (isShown(epoch, every, epochs)) {
      t.set('epoch', epoch);
      draw(model, plane, dots);
      measures = new Measures(model, points);
      errorChart.add('error', epoch, measures.error);
      activeChart.add('active', epoch, measures.active);
    }
  }

  const rowLabels: string[] = [];
  for (let j = 0; j < units; j++) {
    rowLabels.push(`u${j + 1}`);
  }
  const table = t.table('units', rowLabels, ['nearest', 'cosine %', 'fires %']);
  const [found, dead] = report(model, measures, features, names, points.length, table, plane, dots);
  t.set('features found', found);
  t.set('dead units', dead);
  if (dead === units) {
    t.note('Every unit is dead: none fires on any point, so every point is rebuilt as the origin');
  } else if (penalty === 0.0) {
    t.note('With no penalty, nothing asks the code to be sparse and nothing ties a unit to one feature');
  } else if (found === features.length) {
    t.note(`All ${found} hidden directions are found, each by a unit of its own`);
  } else if (units < features.length) {
    t.note(`${units} units cannot give ${features.length} features a direction each. Features found: ${found}; the other units sit between features or never fire`);
  } else {
    t.note(`${found} of ${features.length} hidden directions are found; ${dead} of ${units} units are dead`);
  }
}
