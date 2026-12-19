// Denoising diffusion: destroy a shape with noise a little at a time, then make new samples by undoing it.
//
// Forward, each step shrinks every point slightly and adds Gaussian noise, until the shape is a blob.
// Backward, generation starts from fresh noise and steps back; each step needs the score, the direction in
// which the noised data are more likely. A real model learns the score with a network. Here the data are a
// few known points, so the noised data are exactly a mixture of Gaussians and its score is computed in closed
// form: no network is trained.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

type Pair = [number, number];

/** Newton's method for the square root, written out so every language rounds the same way. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let guess = x > 1.0 ? x : 1.0;
  for (let i = 0; i < 60; i++) {
    guess = 0.5 * (guess + x / guess);
  }
  return guess;
}

/** How much noise each step adds. beta[t] rises in a straight line; signal[t] is what is left of the data. */
class Schedule {
  readonly steps: number;
  readonly beta: number[] = [0.0]; // index 0 is the clean data: no noise yet
  readonly signal: number[] = [1.0]; // the product of (1 - beta) so far, usually written alpha-bar

  constructor(steps: number, first: number, last: number) {
    this.steps = steps;
    for (let t = 1; t <= steps; t++) {
      const beta = steps === 1 ? first : first + ((last - first) * (t - 1)) / (steps - 1);
      this.beta.push(beta);
      this.signal.push(this.signal[t - 1] * (1.0 - beta));
    }
  }
}

/** One forward step: keep sqrt(1 - beta) of the point and add noise of variance beta. */
function noiseStep(x: number, y: number, beta: number, prng: Prng): Pair {
  const keep = squareRoot(1.0 - beta);
  const spread = squareRoot(beta);
  const noiseX = prng.nextGaussian();
  const noiseY = prng.nextGaussian();
  return [keep * x + spread * noiseX, keep * y + spread * noiseY];
}

/** The exact score of the noised data at (x, y): the slope of the log of their density.
 *
 * After noising, data point d is a Gaussian centred on sqrt(signal) * d with variance 1 - signal. The score
 * of that mixture points from (x, y) towards a weighted average of the centres, nearer ones weighing more. */
function score(x: number, y: number, data: number[][], signal: number): Pair {
  const scale = squareRoot(signal);
  const variance = 1.0 - signal;
  const exponents: number[] = [];
  for (const d of data) {
    const dx = x - scale * d[0];
    const dy = y - scale * d[1];
    exponents.push(-(dx * dx + dy * dy) / (2.0 * variance));
  }
  let top = exponents[0];
  for (const e of exponents) {
    top = Math.max(top, e);
  }
  let total = 0.0;
  let meanX = 0.0;
  let meanY = 0.0;
  for (let k = 0; k < data.length; k++) {
    const weight = fmath.exp(exponents[k] - top);
    total += weight;
    meanX += weight * scale * data[k][0];
    meanY += weight * scale * data[k][1];
  }
  return [(meanX / total - x) / variance, (meanY / total - y) / variance];
}

/** One backward step from level t to t - 1: move along the score, undo the shrinking, add a little noise back. */
function denoiseStep(x: number, y: number, data: number[][], schedule: Schedule, t: number, prng: Prng): Pair {
  const beta = schedule.beta[t];
  const [scoreX, scoreY] = score(x, y, data, schedule.signal[t]);
  const grow = squareRoot(1.0 - beta);
  const meanX = (x + beta * scoreX) / grow;
  const meanY = (y + beta * scoreY) / grow;
  if (t === 1) {
    return [meanX, meanY]; // the last step adds no noise
  }
  const spread = squareRoot(beta);
  const noiseX = prng.nextGaussian();
  const noiseY = prng.nextGaussian();
  return [meanX + spread * noiseX, meanY + spread * noiseY];
}

/** The mean squared distance from each point to the nearest data point, shrunk as that noise level shrinks it.
 *
 * At level 0 this is the distance to the data themselves: 0 when every point sits on the shape. */
function distanceToData(xs: number[], ys: number[], data: number[][], signal: number): number {
  const scale = squareRoot(signal);
  let total = 0.0;
  for (let i = 0; i < xs.length; i++) {
    let best = -1.0;
    for (const d of data) {
      const dx = xs[i] - scale * d[0];
      const dy = ys[i] - scale * d[1];
      const square = dx * dx + dy * dy;
      if (best < 0.0 || square < best) {
        best = square;
      }
    }
    total += best;
  }
  return total / xs.length;
}

function show(plane: TracedPlane, points: number[], xs: number[], ys: number[]): void {
  for (let i = 0; i < points.length; i++) {
    plane.move(points[i], xs[i], ys[i]);
  }
}

interface Input {
  data: number[][];
  steps: number;
  every: number;
  beta_first: number;
  beta_last: number;
  seed: number;
  plane: PlaneSpec;
  samples: number;
}

export function run(input: Input, t: Tracer): void {
  const data = input.data;
  const steps = input.steps;
  const every = input.every;
  const schedule = new Schedule(steps, input.beta_first, input.beta_last);
  const prng = new Prng(input.seed);
  t.legend('target', 'Data');
  t.legend('active', 'Sample');

  // Forward: the data themselves are noised, step by step.
  const noising = t.plane('noising', input.plane);
  const chart = t.plot('distance', ['noising', 'sampling'], 'noise level', 'squared distance to the nearest data point');
  const xs = data.map((d) => d[0]);
  const ys = data.map((d) => d[1]);
  const cloud = data.map((_, i) => noising.add(xs[i], ys[i]));
  noising.markAll(cloud, 'target');
  t.set('noise level', 0);
  chart.add('noising', 0, 0.0);
  for (let level = 1; level <= steps; level++) {
    for (let i = 0; i < data.length; i++) {
      [xs[i], ys[i]] = noiseStep(xs[i], ys[i], schedule.beta[level], prng);
    }
    if (level % every === 0 || level === steps) {
      t.set('noise level', level);
      t.set('signal left', schedule.signal[level]);
      show(noising, cloud, xs, ys);
      chart.add('noising', level, distanceToData(xs, ys, data, schedule.signal[level]));
    }
  }
  t.note('The shape is gone: what is left is almost pure noise, whatever the data were');

  // Backward: start from fresh noise and step back with the score of the noised data.
  const sampling = t.plane('sampling', input.plane);
  const shape = data.map((d) => sampling.add(d[0], d[1], null, 'diamond'));
  sampling.markAll(shape, 'target');
  const count = input.samples;
  const sx: number[] = [];
  const sy: number[] = [];
  for (let i = 0; i < count; i++) {
    sx.push(prng.nextGaussian());
    sy.push(prng.nextGaussian());
  }
  const samples: number[] = [];
  for (let i = 0; i < count; i++) {
    samples.push(sampling.add(sx[i], sy[i]));
  }
  sampling.markAll(samples, 'active');
  t.set('noise level', steps);
  t.set('signal left', schedule.signal[steps]);
  chart.add('sampling', steps, distanceToData(sx, sy, data, schedule.signal[steps]));
  for (let level = steps; level > 0; level--) {
    for (let i = 0; i < count; i++) {
      [sx[i], sy[i]] = denoiseStep(sx[i], sy[i], data, schedule, level, prng);
    }
    if ((level - 1) % every === 0) {
      t.set('noise level', level - 1);
      t.set('signal left', schedule.signal[level - 1]);
      show(sampling, samples, sx, sy);
      chart.add('sampling', level - 1, distanceToData(sx, sy, data, schedule.signal[level - 1]));
    }
  }
  const off = distanceToData(sx, sy, data, 1.0);
  t.set('distance to the data', off);
  if (off < 0.01) {
    t.note('Every sample has landed on the shape, at or right beside a data point: the exact score of a small data set can only give that data back');
  } else {
    t.note('The steps were too coarse: the samples stop short of the shape, between the data points');
  }
}
