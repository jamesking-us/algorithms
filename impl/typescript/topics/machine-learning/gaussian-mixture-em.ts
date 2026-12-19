// Gaussian mixture by expectation-maximisation: share each point among bell curves, then refit each curve to its share.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

// The colour of group k on the plane is the colour of state COLOURS[k], so a curve can match its points.
const COLOURS = ['tree', 'active', 'done', 'pivot'];
const SAMPLES = 51;

const LOG_TWO_PI = fmath.log(2.0 * fmath.PI);

/** A weighted sum of one-dimensional normal distributions. */
class Mixture {
  readonly means: number[];
  readonly variances: number[];
  readonly weights: number[];

  constructor(means: number[], variances: number[], weights: number[]) {
    this.means = means;
    this.variances = variances;
    this.weights = weights;
  }

  /** log(weight_k · N(x | mean_k, variance_k)): the log of component k's share of the density at x. */
  logPart(k: number, x: number): number {
    const gap = x - this.means[k];
    return (
      fmath.log(this.weights[k]) - 0.5 * LOG_TWO_PI - 0.5 * fmath.log(this.variances[k]) - (gap * gap) / (2.0 * this.variances[k])
    );
  }

  part(k: number, x: number): number {
    return fmath.exp(this.logPart(k, x));
  }
}

/** Component k's weighted density, sampled across the plane. With k = -1, the whole mixture. */
function curve(plane: TracedPlane, mixture: Mixture, k: number): [number, number][] {
  const line: [number, number][] = [];
  for (let s = 0; s < SAMPLES; s++) {
    const x = plane.xMin() + ((plane.xMax() - plane.xMin()) * s) / (SAMPLES - 1);
    let y: number;
    if (k >= 0) {
      y = mixture.part(k, x);
    } else {
      y = 0.0;
      for (let j = 0; j < mixture.means.length; j++) {
        y += mixture.part(j, x);
      }
    }
    line.push([x, y]);
  }
  return line;
}

/**
 * E step: each component's responsibility for each point, and the log-likelihood of the data.
 *
 * The responsibility of component k for point i is its share of the density at x_i. The
 * shares are worked out from logarithms, shifted by the largest, so that none underflows.
 */
function expectation(xs: number[], mixture: Mixture, shares: TracedGrid): [number[][], number] {
  const count = mixture.means.length;
  const resp: number[][] = [];
  for (let k = 0; k < count; k++) {
    resp.push(new Array<number>(xs.length).fill(0.0));
  }
  let logLikelihood = 0.0;
  for (let i = 0; i < xs.length; i++) {
    const logs: number[] = [];
    for (let k = 0; k < count; k++) {
      logs.push(mixture.logPart(k, xs[i]));
    }
    const top = Math.max(...logs);
    let total = 0.0;
    for (let k = 0; k < count; k++) {
      resp[k][i] = fmath.exp(logs[k] - top);
      total += resp[k][i];
    }
    for (let k = 0; k < count; k++) {
      resp[k][i] /= total;
      shares.setReal(k, i, resp[k][i]);
    }
    logLikelihood += top + fmath.log(total);
  }
  return [resp, logLikelihood];
}

/** M step: refit every component to the points, each point counted by the component's responsibility for it. */
function maximisation(xs: number[], resp: number[][], mixture: Mixture, floor: number): void {
  for (let k = 0; k < mixture.means.length; k++) {
    let amount = 0.0;
    let weightedSum = 0.0;
    for (let i = 0; i < xs.length; i++) {
      amount += resp[k][i];
      weightedSum += resp[k][i] * xs[i];
    }
    if (amount < 1e-12) {
      continue; // a component that explains nothing keeps its old parameters
    }
    const mean = weightedSum / amount;
    let spread = 0.0;
    for (let i = 0; i < xs.length; i++) {
      const gap = xs[i] - mean;
      spread += resp[k][i] * gap * gap;
    }
    mixture.means[k] = mean;
    // A component that shrinks onto one point would have zero variance and infinite density.
    mixture.variances[k] = Math.max(spread / amount, floor);
    mixture.weights[k] = amount / xs.length;
  }
}

/**
 * Alternate the two steps until the log-likelihood stops rising. Return the last log-likelihood.
 *
 * The first `detailed` iterations show every responsibility; after that only the curves and
 * the parameters are shown, and the responsibilities once more at the end.
 */
function em(
  plane: TracedPlane,
  shares: TracedGrid,
  parameters: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  points: number[],
  mixture: Mixture,
  floor: number,
  iterations: number,
  tolerance: number,
  detailed: number,
): number {
  const xs = points.map((p) => plane.x(p));
  const count = mixture.means.length;
  const centres: number[] = [];
  for (let k = 0; k < count; k++) {
    plane.path('component ' + String(k + 1), curve(plane, mixture, k), false, COLOURS[k]);
    centres.push(plane.add(mixture.means[k], mixture.part(k, mixture.means[k]), 'mean ' + String(k + 1), 'diamond'));
    plane.group(centres[k], k);
  }
  plane.path('mixture', curve(plane, mixture, -1), false, 'frontier');
  const owner = new Array<number>(xs.length).fill(-1);
  let previous = 0.0;
  let logLikelihood = 0.0;
  let resp: number[][] = [];
  let skipped = false;
  for (let iteration = 1; iteration <= iterations; iteration++) {
    t.set('iteration', iteration);
    if (iteration === detailed + 1) {
      t.note('Skipping ahead: from here on the responsibilities are worked out without being shown');
    }
    if (iteration > detailed) {
      skipped = true;
      t.pause();
    }
    [resp, logLikelihood] = expectation(xs, mixture, shares);
    t.resume();
    // Colour each point by the component most responsible for it.
    for (let i = 0; i < xs.length; i++) {
      let best = 0;
      for (let k = 1; k < count; k++) {
        if (resp[k][i] > resp[best][i]) {
          best = k;
        }
      }
      if (best !== owner[i]) {
        owner[i] = best;
        plane.group(points[i], best);
      }
    }
    chart.add('log-likelihood', iteration - 1, logLikelihood);
    if (iteration > 1 && logLikelihood - previous < tolerance) {
      t.note('The log-likelihood rose by less than the tolerance: converged');
      break;
    }
    previous = logLikelihood;

    maximisation(xs, resp, mixture, floor);
    for (let k = 0; k < count; k++) {
      parameters.setReal(0, k, mixture.means[k]);
      parameters.setReal(1, k, mixture.variances[k]);
      parameters.setReal(2, k, mixture.weights[k]);
      plane.path('component ' + String(k + 1), curve(plane, mixture, k), false, COLOURS[k]);
      plane.move(centres[k], mixture.means[k], mixture.part(k, mixture.means[k]));
    }
    plane.path('mixture', curve(plane, mixture, -1), false, 'frontier');
  }
  if (skipped) {
    for (let i = 0; i < xs.length; i++) {
      for (let k = 0; k < count; k++) {
        shares.setReal(k, i, resp[k][i]);
      }
    }
  }
  return logLikelihood;
}

interface Input {
  means: number[];
  plane: PlaneSpec;
  points: number[];
  variance: number;
  min_variance: number;
  iterations: number;
  tolerance: number;
  detailed: number;
}

export function run(input: Input, t: Tracer): void {
  const means = [...input.means];
  const count = means.length;
  for (let k = 0; k < count; k++) {
    t.legend(COLOURS[k], 'Component ' + String(k + 1));
  }
  t.legend('frontier', 'Mixture');
  const plane = t.plane('data', input.plane);
  const points = input.points.map((x) => plane.add(x, 0.0));
  const names = means.map((_, k) => String(k + 1));
  const shares = t.table(
    'responsibility',
    names,
    points.map((_, i) => String(i + 1)),
  );
  const parameters = t.table('parameters', ['mean', 'variance', 'weight'], names);
  const mixture = new Mixture(means, new Array<number>(count).fill(input.variance), new Array<number>(count).fill(1.0 / count));
  for (let k = 0; k < count; k++) {
    parameters.setReal(0, k, mixture.means[k]);
    parameters.setReal(1, k, mixture.variances[k]);
    parameters.setReal(2, k, mixture.weights[k]);
  }
  const chart = t.plot('likelihood', ['log-likelihood'], 'iteration', 'log-likelihood');
  em(plane, shares, parameters, chart, t, points, mixture, input.min_variance, input.iterations, input.tolerance, input.detailed);
}
