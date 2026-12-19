// Jacobi and Gauss-Seidel iteration: solve Ax = b by solving each equation for its own unknown, over and over.
//
// Equation i gives x_i = (b_i − Σ_(j≠i) a_ij·x_j) / a_ii. Jacobi computes every new x_i from the previous
// sweep's values; Gauss-Seidel uses each new value as soon as it has it, so later equations in the same
// sweep already see it. Both converge when the matrix is strictly diagonally dominant, and Gauss-Seidel
// also whenever it is symmetric positive definite; Gauss-Seidel is usually about twice as fast.
import type { PlaneSpec, TracedGrid, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// The columns of the table of unknowns.
const JACOBI = 0;
const GAUSS_SEIDEL = 1;
const NAMES = ['Jacobi', 'Gauss-Seidel'];

/** The largest |b_i − (Ax)_i|: how far x is from satisfying the worst of the equations. */
function residual(a: number[][], b: number[], x: number[]): number {
  let worst = 0.0;
  for (let i = 0; i < b.length; i++) {
    let total = b[i];
    for (let j = 0; j < b.length; j++) {
      total -= a[i][j] * x[j];
    }
    worst = Math.max(worst, Math.abs(total));
  }
  return worst;
}

/** One Jacobi sweep: every new value is computed from the old ones, and only then are they all written. */
function jacobiSweep(a: number[][], b: number[], x: TracedGrid): number[] {
  const n = b.length;
  const next = new Array<number>(n).fill(0.0);
  for (let i = 0; i < n; i++) {
    let total = b[i];
    for (let j = 0; j < n; j++) {
      if (j !== i) {
        const known = x.getReal(j, JACOBI); // last sweep's value, even if x_j has a new one already
        total -= a[i][j] * known;
      }
    }
    next[i] = total / a[i][i];
  }
  for (let i = 0; i < n; i++) {
    x.setReal(i, JACOBI, next[i]);
  }
  return next;
}

/** One Gauss-Seidel sweep: each new value is written at once, and the equations after it use it. */
function gaussSeidelSweep(a: number[][], b: number[], x: TracedGrid, plane: TracedPlane | null): number[] {
  const n = b.length;
  const next = new Array<number>(n).fill(0.0);
  for (let i = 0; i < n; i++) {
    let total = b[i];
    for (let j = 0; j < n; j++) {
      if (j !== i) {
        const known = x.getReal(j, GAUSS_SEIDEL); // the newest value of x_j
        total -= a[i][j] * known;
      }
    }
    next[i] = total / a[i][i];
    x.setReal(i, GAUSS_SEIDEL, next[i]);
    if (plane !== null) { // one unknown changes at a time: a step parallel to an axis
      plane.extend('Gauss-Seidel', x.realValue(0, GAUSS_SEIDEL), x.realValue(1, GAUSS_SEIDEL));
    }
  }
  return next;
}

/**
 * Run both methods side by side from the values in x, until each satisfies every equation to within
 * tolerance or maxIterations sweeps have been made. Return the sweeps each needed, or −1 if it did not converge.
 */
function iterate(a: number[][], b: number[], x: TracedGrid, chart: TracedPlot, plane: TracedPlane | null,
  tolerance: number, maxIterations: number, t: Tracer): number[] {
  const n = b.length;
  const values = [JACOBI, GAUSS_SEIDEL].map((method) => {
    const column: number[] = [];
    for (let i = 0; i < n; i++) {
      column.push(x.realValue(i, method));
    }
    return column;
  });
  const running = [true, true];
  const sweeps = [-1, -1];
  for (const method of [JACOBI, GAUSS_SEIDEL]) {
    chart.add(NAMES[method], 0, residual(a, b, values[method]));
  }
  for (let k = 1; k <= maxIterations; k++) {
    t.set('iteration', k);
    for (const method of [JACOBI, GAUSS_SEIDEL]) {
      if (!running[method]) {
        continue;
      }
      if (method === JACOBI) {
        values[method] = jacobiSweep(a, b, x);
        if (plane !== null) { // every unknown changes at once: a diagonal step
          plane.extend('Jacobi', values[method][0], values[method][1]);
        }
      } else {
        values[method] = gaussSeidelSweep(a, b, x, plane);
      }
      const error = residual(a, b, values[method]);
      chart.add(NAMES[method], k, error);
      if (error <= tolerance) {
        running[method] = false;
        sweeps[method] = k;
        for (let i = 0; i < n; i++) {
          x.mark(i, method, 'done');
        }
        t.note(`${NAMES[method]} satisfies every equation to within the tolerance after ${k} sweeps`);
      }
    }
    if (!running[JACOBI] && !running[GAUSS_SEIDEL]) {
      return sweeps;
    }
  }
  for (const method of [JACOBI, GAUSS_SEIDEL]) {
    if (running[method]) {
      for (let i = 0; i < n; i++) {
        x.mark(i, method, 'rejected');
      }
      t.note(`${NAMES[method]} has not converged after ${maxIterations} sweeps`);
    }
  }
  return sweeps;
}

/** The two ends, at the edges of the plane, of the line a·x + b·y = rhs that equation row describes. */
function equationLine(row: number[], rhs: number, plane: TracedPlane): [number, number][] {
  if (Math.abs(row[1]) >= Math.abs(row[0])) {
    return [[plane.xMin(), (rhs - row[0] * plane.xMin()) / row[1]],
      [plane.xMax(), (rhs - row[0] * plane.xMax()) / row[1]]];
  }
  return [[(rhs - row[1] * plane.yMin()) / row[0], plane.yMin()],
    [(rhs - row[1] * plane.yMax()) / row[0], plane.yMax()]];
}

interface Input {
  matrix: number[][];
  b: number[];
  plane?: PlaneSpec;
  start: number[];
  tolerance: number;
  max_iterations: number;
}

export function run(input: Input, t: Tracer): void {
  const a = input.matrix.map((row) => [...row]);
  const b = [...input.b];
  const n = b.length;
  const unknowns: string[] = [];
  for (let i = 0; i < n; i++) {
    unknowns.push(`x${i + 1}`);
  }
  t.grid('equations', {
    values: input.matrix.map((row, i) => [...row, input.b[i]]),
    row_labels: input.matrix.map((_, i) => String(i + 1)), col_labels: [...unknowns, 'b'],
  });
  const x = t.table('x', unknowns, NAMES);
  const chart = t.plot('residual', NAMES, 'sweep', 'largest residual');
  let plane: TracedPlane | null = null;
  if (n === 2 && input.plane !== undefined) {
    t.legend('frontier', 'Jacobi');
    t.legend('path', 'Gauss-Seidel');
    plane = t.plane('iterates', input.plane);
    for (let i = 0; i < n; i++) {
      plane.path(`equation ${i + 1}`, equationLine(a[i], b[i], plane));
    }
    plane.path('Jacobi', [[input.start[0], input.start[1]]], false, 'frontier');
    plane.path('Gauss-Seidel', [[input.start[0], input.start[1]]], false, 'path');
  }
  for (let i = 0; i < n; i++) {
    for (const method of [JACOBI, GAUSS_SEIDEL]) {
      x.setReal(i, method, input.start[i]);
    }
  }
  iterate(a, b, x, chart, plane, input.tolerance, input.max_iterations, t);
}
