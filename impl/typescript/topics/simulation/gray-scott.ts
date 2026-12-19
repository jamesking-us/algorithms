// The Gray-Scott model: two chemicals that react and diffuse, and spots or stripes that appear by themselves.
//
// Every cell of a grid holds amounts u and v of two chemicals. U is fed in at rate F; the reaction U + 2V -> 3V
// turns U into V at rate u * v * v; V is removed at rate F + k. Both spread to the neighbouring cells, U twice as
// fast as V. With dt = 1, each step computes, from the old grid,
//
//     u' = u + (Du * laplacian(u) - u * v * v + F * (1 - u))
//     v' = v + (Dv * laplacian(v) + u * v * v - (F + k) * v)
//
// where the laplacian is the weighted sum of the eight cells around (0.2 for each side, 0.05 for each corner)
// minus the cell itself. The grid wraps round at the edges. Small changes to F and k give spots that divide, worms,
// or nothing at all.
import { Prng, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const SIDE = 0.2;
const CORNER = 0.05;
const DEAD = 0.01; // below this everywhere, v has died out

/** How much more of a chemical the cells around (r, c) hold than (r, c) itself, weighted. */
function laplacian(a: number[][], r: number, c: number): number {
  const n = a.length;
  const up = (r + n - 1) % n;
  const down = (r + 1) % n;
  const left = (c + n - 1) % n;
  const right = (c + 1) % n;
  const sides = a[up][c] + a[r][right] + a[down][c] + a[r][left];
  const corners = a[up][left] + a[up][right] + a[down][right] + a[down][left];
  return SIDE * sides + CORNER * corners - a[r][c];
}

/** One time step for every cell at once. Returns the new u and v. */
function step(u: number[][], v: number[][], feed: number, kill: number, du: number, dv: number): [number[][], number[][]] {
  const n = u.length;
  const newU = Array.from({ length: n }, () => new Array<number>(n).fill(0.0));
  const newV = Array.from({ length: n }, () => new Array<number>(n).fill(0.0));
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      const a = u[r][c];
      const b = v[r][c];
      const reaction = a * b * b;
      newU[r][c] = a + (du * laplacian(u, r, c) - reaction + feed * (1.0 - a));
      newV[r][c] = b + (dv * laplacian(v, r, c) + reaction - (feed + kill) * b);
    }
  }
  return [newU, newV];
}

/** The sum over all cells, in reading order. */
function total(a: number[][]): number {
  let s = 0.0;
  for (const row of a) {
    for (const x of row) {
      s += x;
    }
  }
  return s;
}

/** The largest value in any cell. */
function largest(a: number[][]): number {
  let m = a[0][0];
  for (const row of a) {
    for (const x of row) {
      if (x > m) {
        m = x;
      }
    }
  }
  return m;
}

/** Colour the plane with v (row 0 of the grid along the top) and chart its average. */
function show(plane: TracedPlane, chart: TracedPlot, t: Tracer, v: number[][], steps: number): void {
  const n = v.length;
  t.set('step', steps);
  plane.setField(n, n, (x, y) => v[n - 1 - Math.trunc(y)][Math.trunc(x)]);
  chart.add('average v', steps, total(v) / (n * n));
}

/** Run `steps` steps, showing the grid every `showEvery` of them, and stop early if v dies out. Returns v. */
function grayScott(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  u: number[][],
  v: number[][],
  feed: number,
  kill: number,
  du: number,
  dv: number,
  steps: number,
  showEvery: number,
): number[][] {
  show(plane, chart, t, v, 0);
  for (let s = 1; s <= steps; s++) {
    [u, v] = step(u, v, feed, kill, du, dv);
    if (s % showEvery === 0 || s === steps) {
      show(plane, chart, t, v, s);
      if (largest(v) < DEAD) {
        t.note('v is below 0.01 in every cell: the reaction has died out, and the grid will end up uniform.');
        break;
      }
    }
  }
  return v;
}

interface Input {
  size: number;
  feed: number;
  kill: number;
  du: number;
  dv: number;
  drops: number;
  steps: number;
  show_every: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const n = input.size;
  const prng = new Prng(input.seed);
  const u = Array.from({ length: n }, () => new Array<number>(n).fill(1.0));
  const v = Array.from({ length: n }, () => new Array<number>(n).fill(0.0));
  for (let d = 0; d < input.drops; d++) {
    const top = prng.nextInt(n);
    const left = prng.nextInt(n);
    for (let r = top; r < top + 3; r++) {
      for (let c = left; c < left + 3; c++) {
        u[r % n][c % n] = 0.5;
        v[r % n][c % n] = 0.5;
      }
    }
  }
  const plane = t.plane('v', { x_min: 0, x_max: n - 1, y_min: 0, y_max: n - 1 });
  const chart = t.plot('reaction', ['average v'], 'step', 'v');
  t.set('F', input.feed);
  t.set('k', input.kill);
  grayScott(plane, chart, t, u, v, input.feed, input.kill, input.du, input.dv, input.steps, input.show_every);
}
