// Ridge and lasso regression: least squares with a price on large coefficients, fitted for a range of prices.
import type { PlaneSpec, TracedGrid, TracedPlane, TracedPlot, Tracer } from '#algoviz';

const SAMPLES = 41;

/** 1, x, x², ..., x^degree: a polynomial in x is a linear model in these. */
function features(x: number, degree: number): number[] {
  const row = [1.0];
  for (let k = 0; k < degree; k++) {
    row.push(row[row.length - 1] * x);
  }
  return row;
}

/** 10^exponent by repeated multiplication or division, the same way in every language. */
function powerOfTen(exponent: number): number {
  let value = 1.0;
  for (let k = 0; k < exponent; k++) {
    value *= 10.0;
  }
  for (let k = 0; k < -exponent; k++) {
    value /= 10.0;
  }
  return value;
}

/** Solve a·w = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten. */
function solve(a: number[][], b: number[]): number[] {
  const n = b.length;
  for (let col = 0; col < n; col++) {
    let pivot = col;
    for (let r = col + 1; r < n; r++) {
      if (Math.abs(a[r][col]) > Math.abs(a[pivot][col])) {
        pivot = r;
      }
    }
    [a[col], a[pivot]] = [a[pivot], a[col]];
    [b[col], b[pivot]] = [b[pivot], b[col]];
    for (let r = col + 1; r < n; r++) {
      const factor = a[r][col] / a[col][col];
      for (let c = col; c < n; c++) {
        a[r][c] -= factor * a[col][c];
      }
      b[r] -= factor * b[col];
    }
  }
  const w = new Array<number>(n).fill(0.0);
  for (let r = n - 1; r >= 0; r--) {
    let total = b[r];
    for (let c = r + 1; c < n; c++) {
      total -= a[r][c] * w[c];
    }
    w[r] = total / a[r][r];
  }
  return w;
}

/** Minimise ½·Σ(y - w·row)² + ½·penalty·Σ w_j² (j ≥ 1) exactly, by solving (XᵀX + penalty·I')·w = Xᵀy.
 *
 * I' is the identity with a 0 for the intercept: the intercept is not shrunk. */
function fitRidge(rows: number[][], ys: number[], penalty: number): number[] {
  const size = rows[0].length;
  const a: number[][] = [];
  for (let j = 0; j < size; j++) {
    a.push(new Array<number>(size).fill(0.0));
  }
  const b = new Array<number>(size).fill(0.0);
  for (let j = 0; j < size; j++) {
    for (let k = 0; k < size; k++) {
      for (let i = 0; i < rows.length; i++) {
        a[j][k] += rows[i][j] * rows[i][k];
      }
    }
    for (let i = 0; i < rows.length; i++) {
      b[j] += rows[i][j] * ys[i];
    }
    if (j > 0) {
      a[j][j] += penalty;
    }
  }
  return solve(a, b);
}

/** Move value towards zero by amount, stopping at zero. */
function softThreshold(value: number, amount: number): number {
  if (value > amount) {
    return value - amount;
  }
  if (value < -amount) {
    return value + amount;
  }
  return 0.0;
}

/**
 * Minimise ½·Σ(y - w·row)² + penalty·Σ|w_j| (j ≥ 1) by coordinate descent.
 *
 * Each coordinate in turn is set to its best value with the others held fixed; for the
 * penalised ones that is the least-squares value pulled towards zero, and exactly zero if it
 * is small. Sweeps stop when no coefficient moves by more than 1e-12.
 */
function fitLasso(rows: number[][], ys: number[], penalty: number, sweeps: number): number[] {
  const size = rows[0].length;
  const w = new Array<number>(size).fill(0.0);
  const residuals = [...ys]; // what the current coefficients leave unexplained
  for (let sweep = 0; sweep < sweeps; sweep++) {
    let largest = 0.0;
    for (let j = 0; j < size; j++) {
      // rho: how well column j explains what the other coefficients leave over.
      let rho = 0.0;
      let norm = 0.0;
      for (let i = 0; i < rows.length; i++) {
        rho += rows[i][j] * (residuals[i] + rows[i][j] * w[j]);
        norm += rows[i][j] * rows[i][j];
      }
      if (norm === 0.0) {
        continue;
      }
      const updated = j === 0 ? rho / norm : softThreshold(rho, penalty) / norm;
      const change = updated - w[j];
      for (let i = 0; i < rows.length; i++) {
        residuals[i] -= rows[i][j] * change;
      }
      largest = Math.max(largest, Math.abs(change));
      w[j] = updated;
    }
    if (largest < 1e-12) {
      break;
    }
  }
  return w;
}

/** The polynomial at x, by Horner's rule. */
function evaluate(w: number[], x: number): number {
  let value = 0.0;
  for (let j = w.length - 1; j >= 0; j--) {
    value = value * x + w[j];
  }
  return value;
}

function curve(plane: TracedPlane, w: number[]): [number, number][] {
  const line: [number, number][] = [];
  for (let s = 0; s < SAMPLES; s++) {
    const x = plane.xMin() + ((plane.xMax() - plane.xMin()) * s) / (SAMPLES - 1);
    line.push([x, evaluate(w, x)]);
  }
  return line;
}

/** Fit once for each penalty 10^e, from the smallest. Return the coefficients of every fit. */
function regularisedFits(
  plane: TracedPlane,
  table: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  xs: number[],
  ys: number[],
  degree: number,
  kind: string,
  exponents: number[],
  sweeps: number,
): number[][] {
  const rows = xs.map((x) => features(x, degree));
  const fits: number[][] = [];
  for (let f = 0; f < exponents.length; f++) {
    const penalty = powerOfTen(exponents[f]);
    t.set('lambda', penalty);
    const w = kind === 'ridge' ? fitRidge(rows, ys, penalty) : fitLasso(rows, ys, penalty, sweeps);
    fits.push(w);
    for (let j = 0; j <= degree; j++) {
      table.setReal(f, j, w[j]);
    }
    for (let j = 1; j <= degree; j++) {
      chart.add('w' + String(j), exponents[f], w[j]);
    }
    plane.path('fit', curve(plane, w), false, 'path');
    let error = 0.0;
    for (let i = 0; i < xs.length; i++) {
      const miss = ys[i] - evaluate(w, xs[i]);
      error += miss * miss;
    }
    t.set('training error', error / xs.length);
  }
  return fits;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  degree: number;
  exponents: number[];
  kind: string;
  sweeps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Fit');
  const plane = t.plane('data', input.plane);
  const xs: number[] = [];
  const ys: number[] = [];
  for (const [x, y] of input.points) {
    plane.add(x, y);
    xs.push(x);
    ys.push(y);
  }
  const degree = input.degree;
  const exponents = input.exponents;
  const columns: string[] = [];
  for (let j = 0; j <= degree; j++) {
    columns.push('w' + String(j));
  }
  const table = t.table(
    'coefficients',
    exponents.map((e) => '10^' + String(e)),
    columns,
  );
  const chart = t.plot('shrinkage', columns.slice(1), 'log10 lambda', 'coefficient');
  t.set('penalty', input.kind);
  regularisedFits(plane, table, chart, t, xs, ys, degree, input.kind, exponents, input.sweeps);
}
