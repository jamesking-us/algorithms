// Power iteration: multiply a vector by a matrix again and again, rescaling it to length 1, and it turns towards
// the direction the matrix stretches most: the eigenvector of the eigenvalue largest in size.
//
// Write the start as a mix of eigenvectors. Each multiplication scales every part by its eigenvalue, so
// after k steps the part along the dominant eigenvector has grown by its eigenvalue to the power k, more
// than any other. The Rayleigh quotient v · Av of the unit vector v then estimates that eigenvalue.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/**
 * Return the dominant eigenvalue of the 2×2 matrix, or null if the vector has not settled after maxSteps.
 *
 * The vector has settled when a step turns it by less than tolerance (allowing it to flip, which a
 * negative eigenvalue does at every step).
 */
function powerIteration(
  matrix: TracedGrid, vx: number, vy: number, tolerance: number, maxSteps: number,
  plane: TracedPlane, chart: TracedPlot, t: Tracer,
): number | null {
  const a = matrix.getReal(0, 0);
  const b = matrix.getReal(0, 1);
  const c = matrix.getReal(1, 0);
  const d = matrix.getReal(1, 1);
  let length = Math.sqrt(vx * vx + vy * vy);
  vx /= length;
  vy /= length;
  let point = plane.add(vx, vy, 'v0');
  plane.path('vector v', [[0.0, 0.0], [vx, vy]], false, 'active');
  for (let step = 1; step <= maxSteps; step++) {
    let wx = a * vx + b * vy;
    let wy = c * vx + d * vy;
    plane.path('image A v', [[0.0, 0.0], [wx, wy]], false, 'frontier');
    const rayleigh = vx * wx + vy * wy; // v · Av, with v of length 1
    chart.add('Rayleigh quotient', step, rayleigh);
    t.set('Rayleigh quotient', rayleigh);
    length = Math.sqrt(wx * wx + wy * wy);
    if (length === 0.0) {
      t.note('A v is zero: v lies along an eigenvector whose eigenvalue is 0, and there is nothing to rescale');
      return null;
    }
    wx /= length;
    wy /= length;
    // How far v turned: the smaller of |w − v|² and |w + v|², so that a flip to −v counts as no turn.
    const minus = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
    const plus = (wx + vx) * (wx + vx) + (wy + vy) * (wy + vy);
    const turned = Math.min(minus, plus);
    vx = wx;
    vy = wy;
    plane.mark(point, 'visited');
    point = plane.add(vx, vy, `v${step}`);
    plane.path('vector v', [[0.0, 0.0], [vx, vy]], false, 'active');
    if (turned <= tolerance * tolerance) {
      plane.path('image A v', []);
      plane.mark(point, 'path');
      return rayleigh;
    }
  }
  t.note(`After ${maxSteps} steps v is still turning: no single direction has taken over`);
  return null;
}

/** Points around the circle of radius 1, where every rescaled vector ends. */
function unitCircle(segments: number): [number, number][] {
  const circle: [number, number][] = [];
  for (let k = 0; k < segments; k++) {
    const angle = 2.0 * fmath.PI * k / segments;
    circle.push([fmath.cos(angle), fmath.sin(angle)]);
  }
  return circle;
}

interface Input {
  plane: PlaneSpec;
  matrix: number[][];
  eigenvalue?: number;
  max_steps: number;
  start: [number, number];
  tolerance: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Vector v');
  t.legend('frontier', 'Image A v');
  const plane = t.plane('vectors', input.plane);
  plane.path('unit circle', unitCircle(48), true);
  const matrix = t.grid('A', { values: input.matrix, row_labels: ['1', '2'], col_labels: ['1', '2'] });
  const chart = t.plot('estimates', ['Rayleigh quotient', 'dominant eigenvalue'], 'step', 'estimate');
  if (input.eigenvalue !== undefined) { // the answer, when known, drawn as a level line to compare against
    chart.add('dominant eigenvalue', 1, input.eigenvalue);
    chart.add('dominant eigenvalue', input.max_steps, input.eigenvalue);
  }
  const start = input.start;
  powerIteration(matrix, start[0], start[1], input.tolerance, input.max_steps, plane, chart, t);
}
