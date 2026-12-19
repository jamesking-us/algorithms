// Singular value decomposition of a small grey image, and compression by keeping its first k layers.
//
// Any m-by-n matrix A is a sum of rank-one layers sigma * u * v^T, with orthonormal columns u, orthonormal
// rows v and sigma >= 0 in decreasing order. Find them one at a time: power iteration on A^T A gives the
// row pattern v of the strongest layer, A v gives sigma * u, and subtracting the layer (deflation) leaves a
// residual whose strongest layer is the next one. Keeping the first k layers stores k * (m + n + 1)
// numbers instead of m * n, and the error is exactly what the residual still holds.
import { Prng, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

const MAX_STEPS = 500; // power iteration steps allowed per layer
const SETTLED = 1e-12; // a step that moves the unit vector v by less than this (squared) ends the iteration
const EMPTY = 1e-20; // a residual holding less than this share of the image's energy is treated as zero
const SHOWN = [1, 2, 4, 8]; // the ranks whose storage and error are spelled out
const SHARP = 3; // field samples along each side of a pixel, so that pixels show as blocks

/** Newton's method from above: each step lands nearer the root, until it stops getting smaller. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let r = x > 1.0 ? x : 1.0;
  while (true) {
    const next = 0.5 * (r + x / r);
    if (next >= r) {
      return r;
    }
    r = next;
  }
}

/** The number to one decimal place, written the same way in every language. */
function decimal(value: number): string {
  const tenths = Math.trunc(value * 10.0 + 0.5);
  return String(Math.floor(tenths / 10)) + '.' + String(tenths % 10);
}

/** The sum of the squares of all entries (the squared Frobenius norm), in reading order. */
function energy(a: number[][]): number {
  let total = 0.0;
  for (const row of a) {
    for (const x of row) {
      total += x * x;
    }
  }
  return total;
}

/** Power iteration on A^T A from the unit vector v. Returns sigma, u, v and the number of steps taken. */
function topLayer(a: number[][], v: number[]): [number, number[], number[], number] {
  const m = a.length;
  const n = a[0].length;
  let steps = 0;
  while (steps < MAX_STEPS) {
    steps++;
    const w = new Array<number>(m).fill(0.0); // w = A v
    for (let i = 0; i < m; i++) {
      for (let j = 0; j < n; j++) {
        w[i] += a[i][j] * v[j];
      }
    }
    const z = new Array<number>(n).fill(0.0); // z = A^T w = A^T A v
    for (let j = 0; j < n; j++) {
      for (let i = 0; i < m; i++) {
        z[j] += a[i][j] * w[i];
      }
    }
    const length = squareRoot(sumOfSquares(z));
    if (length === 0.0) {
      break;
    }
    let moved = 0.0;
    for (let j = 0; j < n; j++) {
      z[j] /= length;
      moved += (z[j] - v[j]) * (z[j] - v[j]);
    }
    v = z;
    if (moved <= SETTLED) {
      break;
    }
  }
  let u = new Array<number>(m).fill(0.0); // u = A v / sigma
  for (let i = 0; i < m; i++) {
    for (let j = 0; j < n; j++) {
      u[i] += a[i][j] * v[j];
    }
  }
  const sigma = squareRoot(sumOfSquares(u));
  if (sigma > 0.0) {
    u = u.map((x) => x / sigma);
  }
  return [sigma, u, v, steps];
}

function sumOfSquares(x: number[]): number {
  let total = 0.0;
  for (const value of x) {
    total += value * value;
  }
  return total;
}

/** The value rounded to two decimal places, for display. */
function hundredths(value: number): number {
  const steps = Math.trunc(Math.abs(value) * 100.0 + 0.5);
  if (steps === 0) {
    return 0.0;
  }
  return value < 0.0 ? -steps / 100.0 : steps / 100.0;
}

/** Colour the plane with the matrix, row 0 along the top, each entry a square block. */
function show(plane: TracedPlane, a: number[][], lo: number, hi: number): void {
  const m = a.length;
  const n = a[0].length;
  plane.setField(SHARP * n, SHARP * m,
    (x, y) => hundredths(a[m - 1 - Math.min(m - 1, Math.trunc(y + 0.5))][Math.min(n - 1, Math.trunc(x + 0.5))]), false, lo, hi);
}

/** Peel off up to `ranks` layers, showing each, and return their singular values. */
function svdCompression(image: number[][], ranks: number, prng: Prng, sumView: TracedPlane,
  residualView: TracedPlane, table: TracedGrid, t: Tracer): number[] {
  const m = image.length;
  const n = image[0].length;
  const residual = image.map((row) => [...row]);
  const approx = image.map(() => new Array<number>(n).fill(0.0));
  const total = energy(image);
  const brightest = Math.max(...image.map((row) => Math.max(...row)));
  const sigmas: number[] = [];
  for (let k = 1; k <= ranks; k++) {
    const start: number[] = [];
    for (let j = 0; j < n; j++) {
      start.push(2.0 * prng.nextDouble() - 1.0);
    }
    const length = squareRoot(sumOfSquares(start));
    const [sigma, u, v, steps] = topLayer(residual, start.map((x) => x / length));
    sigmas.push(sigma);
    for (let i = 0; i < m; i++) {
      for (let j = 0; j < n; j++) {
        const layer = sigma * u[i] * v[j];
        residual[i][j] -= layer;
        approx[i][j] += layer;
      }
    }
    show(sumView, approx, 0.0, brightest);
    show(residualView, residual, -brightest / 4.0, brightest / 4.0);
    const left = energy(residual);
    const done = left <= EMPTY * total; // nothing left but rounding error
    const error = done ? 0.0 : 100.0 * squareRoot(left / total);
    const numbers = k * (m + n + 1);
    const row = table.addRow(String(k));
    table.setReal(row, 0, sigma);
    table.set(row, 1, steps);
    table.setReal(row, 2, error);
    table.set(row, 3, numbers);
    t.set('rank', k);
    if (SHOWN.includes(k)) {
      t.note(`Rank ${k}: ${numbers} numbers instead of ${m * n}, error ${decimal(error)}%`);
    }
    if (done) {
      t.note(`Nothing is left: the image has rank ${k}, and ${k} layers rebuild it exactly`);
      break;
    }
  }
  return sigmas;
}

interface Input {
  seed: number;
  image?: number[][];
  levels?: number;
  width?: number;
  height?: number;
  ranks: number;
}

export function run(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  let image: number[][];
  if (input.image !== undefined) {
    image = input.image.map((row) => [...row]);
  } else { // random grey levels
    const levels = input.levels!;
    image = [];
    for (let r = 0; r < input.height!; r++) {
      const row: number[] = [];
      for (let c = 0; c < input.width!; c++) {
        row.push(prng.nextInt(levels));
      }
      image.push(row);
    }
  }
  const m = image.length;
  const n = image[0].length;
  const spec: PlaneSpec = { x_min: -0.5, x_max: n - 0.5, y_min: -0.5, y_max: m - 0.5 };
  const original = t.plane('image', spec);
  const sumView = t.plane('sum of layers', spec);
  const residualView = t.plane('residual', spec);
  const table = t.table('layers', [], ['sigma', 'steps', 'error %', 'numbers']);
  const brightest = Math.max(...image.map((row) => Math.max(...row)));
  if (brightest === 0.0) {
    t.note('The image is black all over: there is nothing to compress');
    return;
  }
  show(original, image, 0.0, brightest);
  t.note(`The image: ${m} rows of ${n} grey levels, ${m * n} numbers`);
  svdCompression(image, input.ranks, prng, sumView, residualView, table, t);
}
