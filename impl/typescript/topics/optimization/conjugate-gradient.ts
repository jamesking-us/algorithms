// Conjugate gradient: solve A·x = b for a symmetric positive definite A, raced against steepest descent.
import type { PlaneSpec, TracedGrid, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// Solving A·x = b is the same as minimising f(x) = ½·xᵀ·A·x − bᵀ·x: its gradient is A·x − b, so
// the residual r = b − A·x points straight downhill and is zero exactly at the solution.

/** The matrix-vector product A·v. */
function times(a: number[][], v: number[]): number[] {
  return [a[0][0] * v[0] + a[0][1] * v[1], a[1][0] * v[0] + a[1][1] * v[1]];
}

function dot(u: number[], v: number[]): number {
  return u[0] * v[0] + u[1] * v[1];
}

/** f(x) = ½·xᵀ·A·x − bᵀ·x, the bowl both methods go down. */
function energy(a: number[][], b: number[], x: number, y: number): number {
  const v = [x, y];
  return 0.5 * dot(v, times(a, v)) - dot(b, v);
}

/** r = b − A·x: how far A·x is from b, and the downhill direction. */
function residual(a: number[][], b: number[], x: number[]): number[] {
  const ax = times(a, x);
  return [b[0] - ax[0], b[1] - ax[1]];
}

function show(vectors: TracedGrid, row: number, v: number[]): void {
  vectors.setReal(row, 0, v[0]);
  vectors.setReal(row, 1, v[1]);
}

/** Run both methods from the same start, one step each in turn, until the residual is below the tolerance. */
export function race(
  plane: TracedPlane, vectors: TracedGrid, chart: TracedPlot, t: Tracer, a: number[][], b: number[],
  start: number[], tolerance: number, maxSteps: number,
): [number[], number[]] {
  const limit = tolerance * tolerance; // compare squared lengths, so no square root is needed

  // Conjugate gradient: the first direction is the residual itself.
  let x = [...start];
  let r = residual(a, b, x);
  let p = [...r];
  let rr = dot(r, r);
  show(vectors, 0, x);
  show(vectors, 1, r);
  show(vectors, 2, p);
  const cg = plane.add(x[0], x[1], 'conjugate gradient');
  plane.path('conjugate gradient trail', [[x[0], x[1]]], false, 'tree');
  chart.add('conjugate gradient', 0, rr);

  // Steepest descent: always along the residual, as far as the bowl keeps going down.
  let sdX = [...start];
  let sdR = residual(a, b, sdX);
  let sdRr = dot(sdR, sdR);
  const sd = plane.add(sdX[0], sdX[1], 'steepest descent');
  plane.path('steepest descent trail', [[sdX[0], sdX[1]]], false, 'active');
  chart.add('steepest descent', 0, sdRr);

  let cgRunning = rr >= limit;
  let sdRunning = sdRr >= limit;
  for (let step = 1; step <= maxSteps; step++) {
    if (!cgRunning && !sdRunning) {
      break;
    }
    t.set('step', step);
    if (cgRunning) {
      const ap = times(a, p);
      // Go along p to the lowest point of the bowl on that line.
      const alpha = rr / dot(p, ap);
      t.set('alpha', alpha);
      plane.path('direction', [[x[0], x[1]], [x[0] + alpha * p[0], x[1] + alpha * p[1]]], false, 'frontier');
      x = [x[0] + alpha * p[0], x[1] + alpha * p[1]];
      r = [r[0] - alpha * ap[0], r[1] - alpha * ap[1]];
      show(vectors, 0, x);
      show(vectors, 1, r);
      plane.move(cg, x[0], x[1]);
      plane.extend('conjugate gradient trail', x[0], x[1]);
      const rrNext = dot(r, r);
      chart.add('conjugate gradient', step, rrNext);
      if (rrNext < limit) {
        cgRunning = false;
        plane.mark(cg, 'done');
        plane.path('direction', []);
        t.set('conjugate gradient solved after', step);
      } else {
        // The next direction: the new residual plus a share of the old direction, chosen so that
        // the two are conjugate (pᵀ·A·p_next = 0) and no later step undoes the progress made along p.
        const beta = rrNext / rr;
        t.set('beta', beta);
        p = [r[0] + beta * p[0], r[1] + beta * p[1]];
        show(vectors, 2, p);
        rr = rrNext;
      }
    }
    if (sdRunning) {
      const ar = times(a, sdR);
      const alpha = sdRr / dot(sdR, ar);
      sdX = [sdX[0] + alpha * sdR[0], sdX[1] + alpha * sdR[1]];
      sdR = [sdR[0] - alpha * ar[0], sdR[1] - alpha * ar[1]];
      sdRr = dot(sdR, sdR);
      plane.move(sd, sdX[0], sdX[1]);
      plane.extend('steepest descent trail', sdX[0], sdX[1]);
      chart.add('steepest descent', step, sdRr);
      if (sdRr < limit) {
        sdRunning = false;
        plane.mark(sd, 'done');
        t.set('steepest descent solved after', step);
      }
    }
  }

  if (cgRunning || sdRunning) {
    t.note(`Reached the steps limit, ${maxSteps}`);
  }
  return [x, sdX];
}

interface Input {
  matrix: number[][];
  rhs: number[];
  plane: PlaneSpec;
  start: number[];
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const a = input.matrix;
  const b = input.rhs;
  const plane = t.plane('landscape', input.plane);
  plane.setField(41, 41, (x, y) => energy(a, b, x, y));
  // The exact answer, by Cramer's rule, so the reader can see where both walks are going.
  const det = a[0][0] * a[1][1] - a[0][1] * a[1][0];
  const answer = plane.add((b[0] * a[1][1] - a[0][1] * b[1]) / det, (a[0][0] * b[1] - b[0] * a[1][0]) / det,
    'solution', 'diamond');
  plane.mark(answer, 'target');
  t.legend('frontier', 'Search direction');
  t.legend('tree', 'Conjugate gradient');
  t.legend('active', 'Steepest descent');
  t.note('Solving A·x = b is going down the bowl ½·xᵀAx − bᵀx; the residual b − A·x points downhill');
  const vectors = t.table('conjugate gradient', ['x', 'residual r', 'direction p'], ['1', '2']);
  const chart = t.plot('residual', ['conjugate gradient', 'steepest descent'], 'step', 'squared length of the residual');
  race(plane, vectors, chart, t, a, b, input.start, input.tolerance, input.max_steps);
}
