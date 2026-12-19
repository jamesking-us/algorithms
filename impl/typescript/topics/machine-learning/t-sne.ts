// t-SNE: lay out high-dimensional points on a plane so that each point keeps roughly the same near neighbours.
//
// First, for every pair of points, an affinity p_ij says how strongly they are neighbours in the original
// space: a bell curve around each point, its width chosen so that every point has about `perplexity`
// effective neighbours. Then the points start at random on the plane, where the affinity q_ij is measured
// with a heavy-tailed curve, 1 / (1 + distance^2). Gradient descent moves the points to make q match p:
// pairs with p > q attract, pairs with p < q repel. The heavy tail lets far-apart clusters drift well apart.
import { Prng, fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

/** An n-by-n matrix of zeros. */
function zeros(n: number): number[][] {
  const result: number[][] = [];
  for (let i = 0; i < n; i++) {
    result.push(new Array<number>(n).fill(0.0));
  }
  return result;
}

function squaredDistances(data: number[][]): number[][] {
  const n = data.length;
  const result = zeros(n);
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < n; j++) {
      let total = 0.0;
      for (let d = 0; d < data[i].length; d++) {
        const diff = data[i][d] - data[j][d];
        total += diff * diff;
      }
      result[i][j] = total;
    }
  }
  return result;
}

/** p_j|i proportional to exp(-beta * d_ij^2), and the entropy of that distribution in nats.
 *
 * Distances are counted from the nearest neighbour's. That changes no probability, but the nearest term is
 * exp(0) = 1, so the sum cannot underflow to 0 however narrow the bell. */
function conditionalRow(distances: number[], i: number, beta: number): [number[], number] {
  let nearest = -1.0;
  for (let j = 0; j < distances.length; j++) {
    if (j !== i && (nearest < 0.0 || distances[j] < nearest)) {
      nearest = distances[j];
    }
  }
  const row: number[] = [];
  let total = 0.0;
  for (let j = 0; j < distances.length; j++) {
    const value = j === i ? 0.0 : fmath.exp(-beta * (distances[j] - nearest));
    row.push(value);
    total += value;
  }
  if (total === 0.0) {
    return [row, 0.0]; // a point with no neighbours at all
  }
  let weighted = 0.0;
  for (let j = 0; j < distances.length; j++) {
    row[j] = row[j] / total;
    weighted += (distances[j] - nearest) * row[j];
  }
  return [row, fmath.log(total) + beta * weighted];
}

/** Find, by bisection, the width (as beta = 1 / 2 sigma^2) that gives point i the wanted perplexity. */
function calibrate(distances: number[], i: number, perplexity: number): number[] {
  const target = fmath.log(perplexity); // perplexity 2^H in bits is e^H in nats
  let beta = 1.0;
  let low = 0.0;
  let high = -1.0; // no upper bound found yet
  let [row, entropy] = conditionalRow(distances, i, beta);
  for (let round = 0; round < 50; round++) {
    if (entropy - target < 1e-5 && target - entropy < 1e-5) {
      break;
    }
    if (entropy > target) {
      low = beta; // too many neighbours: narrow the bell
      beta = high < 0.0 ? beta * 2.0 : (beta + high) / 2.0;
    } else {
      high = beta; // too few: widen it
      beta = (beta + low) / 2.0;
    }
    [row, entropy] = conditionalRow(distances, i, beta);
  }
  return row;
}

/** The symmetric affinities p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs. */
function affinities(data: number[][], perplexity: number, table: TracedGrid): number[][] {
  const n = data.length;
  const distances = squaredDistances(data);
  const conditional: number[][] = [];
  for (let i = 0; i < n; i++) {
    conditional.push(calibrate(distances[i], i, perplexity));
  }
  const p = zeros(n);
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < n; j++) {
      p[i][j] = (conditional[i][j] + conditional[j][i]) / (2.0 * n);
      table.setReal(i, j, p[i][j]);
    }
  }
  return p;
}

/** The unnormalised 1 / (1 + d^2) for every pair on the plane, and their sum. */
function lowAffinities(plane: TracedPlane, points: number[]): [number[][], number] {
  const n = points.length;
  const kernel = zeros(n);
  let total = 0.0;
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < n; j++) {
      if (i !== j) {
        const dx = plane.x(points[i]) - plane.x(points[j]);
        const dy = plane.y(points[i]) - plane.y(points[j]);
        kernel[i][j] = 1.0 / (1.0 + dx * dx + dy * dy);
        total += kernel[i][j];
      }
    }
  }
  return [kernel, total];
}

/** KL(P || Q) = sum of p_ij * log(p_ij / q_ij): what the layout loses about the neighbourhoods. */
function divergence(p: number[][], kernel: number[][], total: number): number {
  let result = 0.0;
  for (let i = 0; i < p.length; i++) {
    for (let j = 0; j < p.length; j++) {
      if (i !== j && p[i][j] > 0.0) {
        result += p[i][j] * fmath.log((p[i][j] * total) / kernel[i][j]);
      }
    }
  }
  return result;
}

/** One step of gradient descent with momentum. Returns the divergence before the step. */
function step(
  p: number[][],
  plane: TracedPlane,
  points: number[],
  velocity: number[][],
  rate: number,
  momentum: number,
  exaggeration: number,
): number {
  const n = points.length;
  const [kernel, total] = lowAffinities(plane, points);
  const loss = divergence(p, kernel, total);
  const gradients: [number, number][] = [];
  for (let i = 0; i < n; i++) {
    let gx = 0.0;
    let gy = 0.0;
    for (let j = 0; j < n; j++) {
      if (i !== j) {
        // 4 (p_ij - q_ij) / (1 + d^2) along y_i - y_j: positive pulls i towards j.
        const strength = 4.0 * (exaggeration * p[i][j] - kernel[i][j] / total) * kernel[i][j];
        gx += strength * (plane.x(points[i]) - plane.x(points[j]));
        gy += strength * (plane.y(points[i]) - plane.y(points[j]));
      }
    }
    gradients.push([gx, gy]);
  }
  for (let i = 0; i < n; i++) {
    velocity[i][0] = momentum * velocity[i][0] - rate * gradients[i][0];
    velocity[i][1] = momentum * velocity[i][1] - rate * gradients[i][1];
    plane.move(points[i], plane.x(points[i]) + velocity[i][0], plane.y(points[i]) + velocity[i][1]);
  }
  return loss;
}

interface Input {
  data: number[][];
  names: string[];
  perplexity: number;
  plane: PlaneSpec;
  seed: number;
  groups: number[];
  iterations: number;
  every: number;
  early: number;
  exaggeration: number;
  rate: number;
  momentum: number;
}

export function run(input: Input, t: Tracer): void {
  const data = input.data;
  const names = input.names;
  const n = data.length;
  const table = t.table('affinity', names, names);
  const p = affinities(data, input.perplexity, table);

  const plane = t.plane('layout', input.plane);
  const prng = new Prng(input.seed);
  const points: number[] = [];
  for (let i = 0; i < n; i++) {
    const x = prng.nextGaussian() * 0.1;
    const y = prng.nextGaussian() * 0.1;
    const point = plane.add(x, y, names[i]);
    plane.group(point, input.groups[i]);
    points.push(point);
  }
  const chart = t.plot('divergence', ['KL divergence'], 'iteration', 'KL(P || Q)');

  const velocity: number[][] = [];
  for (let i = 0; i < n; i++) {
    velocity.push([0.0, 0.0]);
  }
  const iterations = input.iterations;
  const every = input.every;
  const early = input.early;
  t.set('exaggeration', input.exaggeration);
  t.pause(); // the layout is redrawn only every few iterations
  for (let k = 1; k <= iterations; k++) {
    const exaggeration = k <= early ? input.exaggeration : 1.0;
    if (k === early + 1) {
      t.resume();
      t.set('exaggeration', 1.0);
      t.note('Early exaggeration ends: the affinities p are no longer multiplied');
      t.pause();
    }
    const loss = step(p, plane, points, velocity, input.rate, input.momentum, exaggeration);
    if (k % every === 0 || k === iterations) {
      t.resume();
      t.set('iteration', k);
      for (let i = 0; i < n; i++) {
        plane.move(points[i], plane.x(points[i]), plane.y(points[i]));
      }
      chart.add('KL divergence', k, loss);
      t.pause();
    }
  }
  t.resume();
}
