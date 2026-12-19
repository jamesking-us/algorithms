// The diamond-square algorithm: a random landscape on a (2^k + 1) by (2^k + 1) grid of heights, coarse to fine.
//
// Start with the four corners. Then, while the squares are bigger than one cell, halve them in two steps. The
// diamond step sets the middle of every square to the average of its four corners plus a random offset. The square
// step sets the middle of every edge to the average of the points above, right, below and left of it (three on the
// border of the grid) plus a random offset. Every pass the offsets shrink by the roughness factor, so big hills come
// first and small bumps last.
import { Prng, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

const AROUND: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1]]; // above, right, below, left

/** A random number between -amplitude and amplitude. */
function offset(amplitude: number, prng: Prng): number {
  return (2.0 * prng.nextDouble() - 1.0) * amplitude;
}

/** The middle of every step-by-step square: the average of its corners plus an offset. */
function diamondStep(heights: TracedGrid, h: number[][], step: number, amplitude: number, prng: Prng): void {
  const n = h.length;
  const half = Math.floor(step / 2);
  for (let r = half; r < n; r += step) {
    for (let c = half; c < n; c += step) {
      const average = (h[r - half][c - half] + h[r - half][c + half] + h[r + half][c + half] + h[r + half][c - half]) / 4.0;
      h[r][c] = average + offset(amplitude, prng);
      heights.setReal(r, c, h[r][c]);
      heights.mark(r, c, 'frontier');
    }
  }
}

/** The middle of every edge: the average of the points half a step away that exist, plus an offset. */
function squareStep(heights: TracedGrid, h: number[][], step: number, amplitude: number, prng: Prng): void {
  const n = h.length;
  const half = Math.floor(step / 2);
  for (let r = 0; r < n; r += half) {
    for (let c = (r + half) % step; c < n; c += step) {
      let total = 0.0;
      let count = 0;
      for (const [dr, dc] of AROUND) {
        const nr = r + dr * half;
        const nc = c + dc * half;
        if (0 <= nr && nr < n && 0 <= nc && nc < n) {
          total += h[nr][nc];
          count++;
        }
      }
      h[r][c] = total / count + offset(amplitude, prng);
      heights.setReal(r, c, h[r][c]);
    }
  }
}

/** Draw the heights known so far, every `step`th row and column, as a landscape. Row 0 of the grid is the far
 * edge of the plane. */
function showLandscape(plane: TracedPlane, h: number[][], step: number): void {
  const n = h.length;
  const points = Math.floor((n - 1) / step) + 1;
  plane.setField(points, points, (x, y) => h[n - 1 - Math.trunc(y)][Math.trunc(x)], true);
}

/** Fill in every height, pass by pass. */
function diamondSquare(
  heights: TracedGrid,
  plane: TracedPlane,
  t: Tracer,
  h: number[][],
  amplitude: number,
  roughness: number,
  prng: Prng,
): void {
  const n = h.length;
  let step = n - 1;
  showLandscape(plane, h, step);
  while (step > 1) {
    t.set('step', step);
    t.set('offsets up to', amplitude);
    diamondStep(heights, h, step, amplitude, prng);
    squareStep(heights, h, step, amplitude, prng);
    step = Math.floor(step / 2);
    amplitude *= roughness;
    showLandscape(plane, h, step);
  }
}

interface Input {
  size: number;
  corners: number[];
  amplitude: number;
  roughness: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Corner');
  t.legend('frontier', 'Set by a diamond step');
  const n = input.size;
  const prng = new Prng(input.seed);
  const labels = Array.from({ length: n }, (_, i) => String(i));
  const heights = t.table('heights', labels, labels);
  const plane = t.plane('landscape', { x_min: 0, x_max: n - 1, y_min: 0, y_max: n - 1 });
  const h = Array.from({ length: n }, () => new Array<number>(n).fill(0.0));
  const corners: [number, number][] = [[0, 0], [0, n - 1], [n - 1, n - 1], [n - 1, 0]];
  for (let k = 0; k < Math.min(corners.length, input.corners.length); k++) {
    const [r, c] = corners[k];
    h[r][c] = input.corners[k];
    heights.setReal(r, c, h[r][c]);
    heights.mark(r, c, 'done');
  }
  t.set('roughness', input.roughness);
  diamondSquare(heights, plane, t, h, input.amplitude, input.roughness, prng);
}
