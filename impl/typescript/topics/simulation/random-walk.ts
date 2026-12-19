// Random walks on the square lattice: at every step, move one unit up, right, down or left at random.
//
// After n steps a walker is typically about the square root of n from where it started, not n:
// the steps point every which way and mostly cancel. A self-avoiding walk never steps onto a site
// it has already visited, and so can walk itself into a dead end.
import { Prng, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const DX = [0, 1, 0, -1]; // up, right, down, left
const DY = [1, 0, -1, 0];
const TRAILS = ['tree', 'active', 'done', 'pivot']; // a colour for each walker's trail, matching its group

/** Several independent walkers, all starting at the origin and stepping together. Returns where they end. */
function randomWalks(plane: TracedPlane, chart: TracedPlot, walkers: number, steps: number, prng: Prng): [number, number][] {
  const x = new Array<number>(walkers).fill(0);
  const y = new Array<number>(walkers).fill(0);
  const points: number[] = [];
  for (let k = 0; k < walkers; k++) {
    points.push(plane.add(0, 0));
    plane.group(points[k], k);
    plane.path(`walker ${k + 1}`, [[0, 0]], false, TRAILS[k % TRAILS.length]);
  }
  for (let n = 1; n <= steps; n++) {
    let total = 0; // the sum of the squared distances from the origin
    for (let k = 0; k < walkers; k++) {
      const d = prng.nextInt(4);
      x[k] += DX[d];
      y[k] += DY[d];
      plane.move(points[k], x[k], y[k]);
      plane.extend(`walker ${k + 1}`, x[k], y[k]);
      total += x[k] * x[k] + y[k] * y[k];
    }
    chart.add('distance', n, Math.sqrt(total / walkers));
    chart.add('√n', n, Math.sqrt(n));
  }
  return x.map((xk, k) => [xk, y[k]]);
}

/** One walker that only steps onto sites it has not visited. Stops after `steps` or when it is trapped.
 *
 * Returns the sites it visited, in order. */
function selfAvoidingWalk(plane: TracedPlane, chart: TracedPlot, t: Tracer, steps: number, prng: Prng): [number, number][] {
  let x = 0;
  let y = 0;
  const visited = new Set<string>(['0,0']);
  const sites: [number, number][] = [[0, 0]];
  const walker = plane.add(0, 0);
  plane.group(walker, 0);
  plane.path('walker 1', [[0, 0]], false, TRAILS[0]);
  for (let n = 1; n <= steps; n++) {
    const free: number[] = [];
    for (let d = 0; d < 4; d++) {
      if (!visited.has(`${x + DX[d]},${y + DY[d]}`)) {
        free.push(d);
      }
    }
    if (free.length === 0) {
      plane.mark(walker, 'rejected');
      t.note(`Trapped after ${n - 1} steps: every neighbouring site has been visited already.`);
      break;
    }
    const d = free[prng.nextInt(free.length)];
    x += DX[d];
    y += DY[d];
    visited.add(`${x},${y}`);
    sites.push([x, y]);
    plane.move(walker, x, y);
    plane.extend('walker 1', x, y);
    t.set('choices', free.length);
    chart.add('distance', n, Math.sqrt(x * x + y * y));
    chart.add('√n', n, Math.sqrt(n));
  }
  return sites;
}

interface Input {
  plane: PlaneSpec;
  walkers: number;
  steps: number;
  self_avoiding: boolean;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('lattice', input.plane);
  const chart = t.plot('distance', ['distance', '√n'], 'steps', 'distance from the start');
  const prng = new Prng(input.seed);
  if (input.self_avoiding) {
    selfAvoidingWalk(plane, chart, t, input.steps, prng);
  } else {
    randomWalks(plane, chart, input.walkers, input.steps, prng);
  }
}
