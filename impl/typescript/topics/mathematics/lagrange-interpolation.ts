// Lagrange interpolation: the one polynomial of lowest degree through a set of points, built as a sum of basis polynomials.
//
// The basis polynomial L_i is 1 at the i-th point's x and 0 at every other point's x. Scaled by y_i, it
// passes through point i and vanishes at the others, so adding the scaled basis polynomials of all the
// points gives a curve through every one of them.
import { fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

/** L_i(x): the product over every other node j of (x − x_j) / (x_i − x_j). */
function basis(xs: number[], i: number, x: number): number {
  let product = 1.0;
  for (let j = 0; j < xs.length; j++) {
    if (j !== i) {
      product *= (x - xs[j]) / (xs[i] - xs[j]);
    }
  }
  return product;
}

/** Return the interpolating polynomial at each sample x, drawing it as the terms y_i · L_i are added. */
function interpolate(xs: number[], ys: number[], samples: number[], plane: TracedPlane, nodes: number[]): number[] {
  const total = new Array<number>(samples.length).fill(0.0);
  for (let i = 0; i < xs.length; i++) {
    plane.mark(nodes[i], 'active');
    const term: [number, number][] = [];
    for (let k = 0; k < samples.length; k++) {
      const height = ys[i] * basis(xs, i, samples[k]);
      term.push([samples[k], height]);
      total[k] += height;
    }
    plane.path('newest term', term, false, 'frontier');
    plane.path('interpolant', samples.map((s, k): [number, number] => [s, total[k]]), false, 'path');
    plane.mark(nodes[i], 'done');
  }
  plane.path('newest term', []);
  return total;
}

/** Runge's function 1 / (1 + 25x²): smooth, yet hard to interpolate at equally spaced points. */
function runge(x: number): number {
  return 1.0 / (1.0 + 25.0 * x * x);
}

interface Input {
  plane: PlaneSpec;
  points?: [number, number][];
  nodes?: number;
  spacing?: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'The newest term');
  t.legend('path', 'Interpolant');
  const plane = t.plane('plane', input.plane);
  const xs: number[] = [];
  const ys: number[] = [];
  if (input.points !== undefined) {
    for (const [x, y] of input.points) {
      xs.push(x);
      ys.push(y);
    }
  } else {
    // Samples of Runge's function at n nodes on [-1, 1], equally spaced or at Chebyshev points.
    const n = input.nodes!;
    for (let k = 0; k < n; k++) {
      let x: number;
      if (input.spacing === 'chebyshev') {
        x = -fmath.cos((2 * k + 1) * fmath.PI / (2 * n)); // crowded towards the ends
      } else {
        x = -1.0 + 2.0 * k / (n - 1);
      }
      xs.push(x);
      ys.push(runge(x));
    }
  }
  const count = 80;
  const samples: number[] = [];
  for (let k = 0; k <= count; k++) {
    samples.push(plane.xMin() + (plane.xMax() - plane.xMin()) * k / count);
  }
  if (input.points === undefined) {
    plane.path("Runge's function", samples.map((x): [number, number] => [x, runge(x)]));
  }
  const nodes = xs.map((_, i) => plane.add(xs[i], ys[i], `P${i}`));
  const curve = interpolate(xs, ys, samples, plane, nodes);
  t.set('degree', xs.length - 1);
  if (input.points === undefined) {
    let worst = 0.0; // how far the interpolant strays from the function between -1 and 1
    for (let k = 0; k < samples.length; k++) {
      if (-1.0 <= samples[k] && samples[k] <= 1.0) {
        worst = Math.max(worst, Math.abs(curve[k] - runge(samples[k])));
      }
    }
    t.set('largest error', worst);
  }
}
