// Double descent: test error falls, peaks where the model can just fit the training points, then falls again.
//
// Noisy samples of a curve are fitted with the first p Legendre polynomials, for growing p. Each fit is the
// least-squares solution of smallest norm: with fewer features than points that is ordinary least squares,
// with more it is the interpolating fit with the smallest weights. It is found by solving the regularised
// normal equations with a ridge term so small that it only decides between the interpolating fits.
import { Prng, fmath, type PlaneSpec, type Tracer } from '#algoviz';

type Matrix = number[][];

/** The curve the data are noisy samples of. */
function target(x: number): number {
  return fmath.sin(3.0 * x);
}

/** The first `count` Legendre polynomials at x, by their three-term recurrence. */
function legendre(x: number, count: number): number[] {
  const values = [1.0, x];
  for (let k = 1; k < count - 1; k++) {
    values.push(((2 * k + 1) * x * values[k] - k * values[k - 1]) / (k + 1));
  }
  return values.slice(0, count);
}

/** Solve a·x = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten. */
function solve(a: Matrix, b: number[]): number[] {
  const n = b.length;
  for (let column = 0; column < n; column++) {
    let pivot = column;
    for (let row = column + 1; row < n; row++) {
      if (Math.abs(a[row][column]) > Math.abs(a[pivot][column])) {
        pivot = row;
      }
    }
    [a[column], a[pivot]] = [a[pivot], a[column]];
    [b[column], b[pivot]] = [b[pivot], b[column]];
    for (let row = column + 1; row < n; row++) {
      const factor = a[row][column] / a[column][column];
      for (let k = column; k < n; k++) {
        a[row][k] -= factor * a[column][k];
      }
      b[row] -= factor * b[column];
    }
  }
  const x = new Array<number>(n).fill(0.0);
  for (let row = n - 1; row >= 0; row--) {
    let total = b[row];
    for (let k = row + 1; k < n; k++) {
      total -= a[row][k] * x[k];
    }
    x[row] = total / a[row][row];
  }
  return x;
}

/** An n by n matrix of zeros. */
function zeros(n: number): Matrix {
  const result: Matrix = [];
  for (let i = 0; i < n; i++) {
    result.push(new Array<number>(n).fill(0.0));
  }
  return result;
}

/** The weights w minimising |features·w - ys|² + ridge·|w|².
 *
 * As the ridge goes to zero this is the least-squares fit of smallest norm. With no more features than
 * points, solve the p by p system (FᵀF + ridge·I)·w = Fᵀy. With more, solve the n by n system
 * (F·Fᵀ + ridge·I)·a = y and take w = Fᵀa: the same w, from a smaller and better-behaved system. */
function fit(features: Matrix, ys: number[], ridge: number): number[] {
  const n = ys.length;
  const p = features[0].length;
  if (p <= n) {
    const gram = zeros(p);
    const right = new Array<number>(p).fill(0.0);
    for (let i = 0; i < p; i++) {
      for (let j = 0; j < p; j++) {
        let total = 0.0;
        for (let k = 0; k < n; k++) {
          total += features[k][i] * features[k][j];
        }
        gram[i][j] = total;
      }
      gram[i][i] += ridge;
      let total = 0.0;
      for (let k = 0; k < n; k++) {
        total += features[k][i] * ys[k];
      }
      right[i] = total;
    }
    return solve(gram, right);
  }
  const gram = zeros(n);
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < n; j++) {
      let total = 0.0;
      for (let k = 0; k < p; k++) {
        total += features[i][k] * features[j][k];
      }
      gram[i][j] = total;
    }
    gram[i][i] += ridge;
  }
  const a = solve(gram, [...ys]);
  const weights: number[] = [];
  for (let k = 0; k < p; k++) {
    let total = 0.0;
    for (let i = 0; i < n; i++) {
      total += features[i][k] * a[i];
    }
    weights.push(total);
  }
  return weights;
}

function predict(weights: number[], x: number): number {
  const basis = legendre(x, weights.length);
  let total = 0.0;
  for (let k = 0; k < weights.length; k++) {
    total += weights[k] * basis[k];
  }
  return total;
}

function meanSquaredError(weights: number[], xs: number[], ys: number[]): number {
  let total = 0.0;
  for (let k = 0; k < xs.length; k++) {
    const gap = predict(weights, xs[k]) - ys[k];
    total += gap * gap;
  }
  return total / xs.length;
}

/** An error in thousandths, to the nearest whole one: small errors would otherwise print with an exponent. */
function thousandths(x: number): number {
  return Math.trunc(x * 1000.0 + 0.5);
}

function clamp(value: number, low: number, high: number): number {
  return value < low ? low : value > high ? high : value;
}

interface Input {
  points: number;
  noise: number;
  ridge: number;
  sizes: number[];
  seed: number;
  grid: number;
  plane: PlaneSpec;
}

export function run(input: Input, t: Tracer): void {
  const count = input.points;
  const noise = input.noise;
  const ridge = input.ridge;
  const sizes = input.sizes;
  const prng = new Prng(input.seed);
  // Training points evenly spaced, each a sample of the curve plus noise.
  const xs: number[] = [];
  const ys: number[] = [];
  for (let k = 0; k < count; k++) {
    const x = count > 1 ? -0.95 + (1.9 * k) / (count - 1) : 0.0;
    const bump = prng.nextGaussian();
    xs.push(x);
    ys.push(target(x) + noise * bump);
  }
  // Test points: the curve itself, on a fine grid.
  const grid = input.grid;
  const testXs: number[] = [];
  for (let k = 0; k < grid; k++) {
    testXs.push(-1.0 + (2.0 * k) / (grid - 1));
  }
  const testYs = testXs.map((x) => target(x));

  t.legend('done', 'The true curve');
  t.legend('target', 'The fitted curve');
  const plane = t.plane('data', input.plane);
  const low = plane.yMin();
  const high = plane.yMax();
  plane.path(
    'truth',
    testXs.map((x, k): [number, number] => [x, testYs[k]]),
    false,
    'done',
  );
  for (let k = 0; k < count; k++) {
    plane.add(xs[k], clamp(ys[k], low, high));
  }
  const chart = t.plot('error', ['test', 'train'], 'features', 'mean squared error');
  t.set('training points', count);

  let worst = 0;
  let worstError = 0.0;
  let lastError = 0.0;
  for (let index = 0; index < sizes.length; index++) {
    const p = sizes[index];
    const features = xs.map((x) => legendre(x, p));
    const weights = fit(features, ys, ridge);
    const trainError = meanSquaredError(weights, xs, ys);
    const testError = meanSquaredError(weights, testXs, testYs);
    t.set('features', p);
    // A fit that leaves the picture is drawn along its edge.
    plane.path(
      'fit',
      testXs.map((x): [number, number] => [x, clamp(predict(weights, x), low, high)]),
      false,
      'target',
    );
    chart.add('train', p, trainError);
    chart.add('test', p, testError);
    if (p === count) {
      if (ridge > 1e-6) {
        t.note(`${p} features for ${count} points: the fit could reach every point, but the ridge makes the weights that takes too costly`);
      } else if (noise === 0.0) {
        t.note(`${p} features for ${count} points: one fit passes through them all, and with no noise in the points it lies on the curve`);
      } else {
        t.note(`${p} features for ${count} points: the fit must pass through every noisy point, and only one fit can`);
      }
    }
    if (index === 0 || testError > worstError) {
      worst = p;
      worstError = testError;
    }
    lastError = testError;
  }

  t.set('worst test error at features', worst);
  t.set('worst test error x 1000', thousandths(worstError));
  t.set('last test error x 1000', thousandths(lastError));
  if (worstError > 10.0 * lastError && count - 2 <= worst && worst <= count + 2) {
    t.note(`Test error peaks at ${worst} features, where the model can only just fit the ${count} points, and falls again beyond`);
  } else {
    t.note(`No peak stands out near ${count} features in this sweep`);
  }
}
