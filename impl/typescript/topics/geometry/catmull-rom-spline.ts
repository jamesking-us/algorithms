// Catmull-Rom spline: a smooth curve through every control point, built one segment at a time.
//
// The segment from P[i] to P[i+1] is a cubic that leaves P[i] along a tangent taken from its
// neighbours P[i-1] and P[i+1], and arrives at P[i+1] along a tangent taken from P[i] and P[i+2].
// How far apart the points are counted to be (the knot spacing, |P[i+1] - P[i]| to the power
// alpha) decides how much the curve overshoots: alpha 0 is uniform, 1/2 centripetal, 1 chordal.
import { fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

const STATES = ['done', 'path', 'target']; // the colour of the curve drawn for each alpha in turn

/** The usual names of the three common choices of alpha. */
function name(alpha: number): string {
  if (alpha === 0.0) {
    return 'uniform';
  }
  if (alpha === 0.5) {
    return 'centripetal';
  }
  if (alpha === 1.0) {
    return 'chordal';
  }
  return 'other';
}

/** |b - a| to the power alpha, as exp(alpha * log(|b - a|^2) / 2). Equal points count as 1 apart. */
function knotGap(ax: number, ay: number, bx: number, by: number, alpha: number): number {
  const dx = bx - ax;
  const dy = by - ay;
  const d2 = dx * dx + dy * dy;
  if (d2 === 0.0) {
    return 1.0;
  }
  return fmath.exp(alpha * fmath.log(d2) / 2.0);
}

/**
 * The tangent at point i, scaled to a segment whose knot gap is `span`.
 *
 * It blends the chord into i and the chord out of i, each divided by its knot gap. With equal
 * gaps it is simply (P[i+1] - P[i-1]) / 2.
 */
function tangent(xs: number[], ys: number[], gaps: number[], i: number, span: number): [number, number] {
  const g0 = gaps[i - 1]; // from i-1 to i
  const g1 = gaps[i]; // from i to i+1
  const tx = (xs[i] - xs[i - 1]) / g0 - (xs[i + 1] - xs[i - 1]) / (g0 + g1) + (xs[i + 1] - xs[i]) / g1;
  const ty = (ys[i] - ys[i - 1]) / g0 - (ys[i + 1] - ys[i - 1]) / (g0 + g1) + (ys[i + 1] - ys[i]) / g1;
  return [tx * span, ty * span]; // per unit of the segment's own parameter, which runs from 0 to 1
}

/** The cubic that starts at p with slope m and ends at q with slope n, at s between 0 and 1. */
function hermite(p: number, m: number, q: number, n: number, s: number): number {
  const s2 = s * s;
  const s3 = s2 * s;
  return (2.0 * s3 - 3.0 * s2 + 1.0) * p + (s3 - 2.0 * s2 + s) * m + (-2.0 * s3 + 3.0 * s2) * q + (s3 - s2) * n;
}

/** The control points steering segment `seg`: its two ends and their outer neighbours. */
function neighbourhood(control: number[], seg: number): number[] {
  const result: number[] = [];
  for (let k = Math.max(seg - 1, 0); k < Math.min(seg + 3, control.length); k++) {
    result.push(control[k]);
  }
  return result;
}

/** Draw the spline through the control points, `steps` pieces per segment. Returns the points drawn. */
export function catmullRom(
  plane: TracedPlane, t: Tracer, control: number[], alpha: number, steps: number, curve: string, state: string,
): [number, number][] {
  const n = control.length;
  // One extra point at each end, the mirror image of the second point, so every segment has four.
  const xs = [2.0 * plane.x(control[0]) - plane.x(control[1]), ...control.map((p) => plane.x(p))];
  const ys = [2.0 * plane.y(control[0]) - plane.y(control[1]), ...control.map((p) => plane.y(p))];
  xs.push(2.0 * plane.x(control[n - 1]) - plane.x(control[n - 2]));
  ys.push(2.0 * plane.y(control[n - 1]) - plane.y(control[n - 2]));
  const gaps: number[] = [];
  for (let k = 0; k < n + 1; k++) {
    gaps.push(knotGap(xs[k], ys[k], xs[k + 1], ys[k + 1], alpha));
  }

  const drawn: [number, number][] = [[xs[1], ys[1]]];
  plane.path(curve, drawn, false, state);
  for (let seg = 0; seg < n - 1; seg++) {
    const a = seg + 1; // the segment runs from xs[a] to xs[a + 1]; xs[a - 1] and xs[a + 2] steer it
    t.set('segment', `P${seg} to P${seg + 1}`);
    plane.markAll(neighbourhood(control, seg), 'frontier');
    plane.markAll([control[seg], control[seg + 1]], 'active');
    const [mx, my] = tangent(xs, ys, gaps, a, gaps[a]);
    const [nx, ny] = tangent(xs, ys, gaps, a + 1, gaps[a]);
    // A third of each tangent, drawn from its end of the segment: the handles of the same curve as a Bezier.
    plane.path('tangents', [[xs[a] + mx / 3.0, ys[a] + my / 3.0], [xs[a], ys[a]]], false, 'pivot');
    plane.path('arriving tangent', [[xs[a + 1], ys[a + 1]], [xs[a + 1] - nx / 3.0, ys[a + 1] - ny / 3.0]],
      false, 'pivot');
    for (let k = 1; k <= steps; k++) {
      const s = k / steps;
      const x = hermite(xs[a], mx, xs[a + 1], nx, s);
      const y = hermite(ys[a], my, ys[a + 1], ny, s);
      drawn.push([x, y]);
      plane.extend(curve, x, y);
    }
    plane.markAll(neighbourhood(control, seg), 'idle');
  }
  plane.path('tangents', []);
  plane.path('arriving tangent', []);
  return drawn;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  alphas: number[];
  steps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('tree', 'Control polygon');
  t.legend('active', 'Ends of the segment');
  t.legend('frontier', 'Neighbours that set the tangents');
  t.legend('pivot', 'Tangent handles');
  const plane = t.plane('plane', input.plane);
  const control = input.points.map(([x, y], i) => plane.add(x, y, `P${i}`));
  plane.path('control polygon', control.map((p) => [plane.x(p), plane.y(p)]), false, 'tree');
  input.alphas.forEach((alpha, k) => {
    const state = STATES[k % STATES.length];
    t.legend(state, `Curve, ${name(alpha)}`);
    t.set('alpha', alpha);
    t.note(`The ${name(alpha)} spline`);
    catmullRom(plane, t, control, alpha, input.steps, `${name(alpha)} curve`, state);
  });
}
