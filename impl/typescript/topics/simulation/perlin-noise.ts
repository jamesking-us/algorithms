// Perlin noise: smooth random-looking values from random gradients fixed at the points of a lattice.
//
// Each lattice point gets a random gradient: a slope in one dimension, a unit vector in two. The
// noise at a point between lattice points blends what the gradients of the surrounding lattice
// points predict for it, weighting them with the fade curve 6u^5 - 15u^4 + 10u^3, which is flat at
// both ends so that the pieces join without kinks. The noise is 0 at every lattice point. Adding
// octaves, copies at double the frequency and half the amplitude, gives finer detail.
import { Prng, fmath, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const TAU = 6.283185307179586;

/** 6u^5 - 15u^4 + 10u^3: 0 at 0 and 1 at 1, with zero slope and curvature at both ends. */
function fade(u: number): number {
  return u * u * u * (u * (u * 6.0 - 15.0) + 10.0);
}

/** Noise at x, from 0 to the number of cells: blend the lines through the two nearest lattice points. */
function noise1d(gradients: number[], x: number, smooth: boolean): number {
  const i = Math.min(Math.trunc(x), gradients.length - 2);
  const u = x - i;
  const left = gradients[i] * u; // what the gradient at i predicts for x
  const right = gradients[i + 1] * (u - 1.0); // what the gradient at i + 1 predicts
  const weight = smooth ? fade(u) : u;
  return left + weight * (right - left);
}

/** Noise at (x, y): each corner of the cell contributes its gradient's dot product with the offset to the point. */
function noise2d(gradients: [number, number][][], x: number, y: number): number {
  const cells = gradients.length - 1;
  const i = Math.min(Math.trunc(x), cells - 1);
  const j = Math.min(Math.trunc(y), cells - 1);
  const u = x - i;
  const v = y - j;
  let [gx, gy] = gradients[j][i];
  const corner00 = gx * u + gy * v;
  [gx, gy] = gradients[j][i + 1];
  const corner10 = gx * (u - 1.0) + gy * v;
  [gx, gy] = gradients[j + 1][i];
  const corner01 = gx * u + gy * (v - 1.0);
  [gx, gy] = gradients[j + 1][i + 1];
  const corner11 = gx * (u - 1.0) + gy * (v - 1.0);
  const fu = fade(u);
  const fv = fade(v);
  const bottom = corner00 + fu * (corner10 - corner00);
  const top = corner01 + fu * (corner11 - corner01);
  return bottom + fv * (top - bottom);
}

/** Sample the sum of the octaves `samples` times per cell. Octave k has 2^k times as many cells and half the
 * amplitude of octave k - 1. Returns the samples. */
function perlin1d(plane: TracedPlane, chart: TracedPlot | null, octaves: number[][], samples: number, smooth: boolean): number[] {
  const gradients = octaves[0];
  const cells = gradients.length - 1;
  for (let i = 0; i < cells + 1; i++) {
    plane.path(`gradient ${i}`, [[i - 0.25, -0.25 * gradients[i]], [i + 0.25, 0.25 * gradients[i]]], false, 'visited');
  }
  const values: number[] = [];
  for (let s = 0; s < cells * samples + 1; s++) {
    const x = s / samples;
    if (s % samples === 0 && s < cells * samples) {
      const i = Math.floor(s / samples); // a new cell: show the two lines the noise blends across it
      plane.path('left line', [[i, 0.0], [i + 1.0, gradients[i]]], false, 'frontier');
      plane.path('right line', [[i, -gradients[i + 1]], [i + 1.0, 0.0]], false, 'pivot');
    }
    let total = 0.0;
    let amplitude = 1.0;
    let frequency = 1.0;
    for (let k = 0; k < octaves.length; k++) {
      const value = amplitude * noise1d(octaves[k], x * frequency, smooth);
      if (chart !== null) {
        chart.add(`octave ${k + 1}`, x, value);
      }
      total += value;
      amplitude *= 0.5;
      frequency *= 2.0;
    }
    plane.extend('noise', x, total);
    values.push(total);
  }
  plane.path('left line', []);
  plane.path('right line', []);
  return values;
}

/** Fill the table with the noise at the centres of `samples` by `samples` squares in every cell, then colour the
 * whole plane. */
function perlin2d(plane: TracedPlane, table: TracedGrid, gradients: [number, number][][], samples: number): void {
  const cells = gradients.length - 1;
  for (let j = 0; j < cells + 1; j++) {
    for (let i = 0; i < cells + 1; i++) {
      const [gx, gy] = gradients[j][i];
      plane.add(i, j);
      plane.path(`gradient ${i},${j}`, [[i, j], [i + 0.4 * gx, j + 0.4 * gy]], false, 'visited');
    }
  }
  const n = cells * samples;
  const probe = plane.add(0.0, 0.0, 'sample', 'diamond');
  for (let r = 0; r < n; r++) {
    const y = (2 * (n - 1 - r) + 1) / (2 * samples); // the table's top row is the top of the plane
    for (let c = 0; c < n; c++) {
      const x = (2 * c + 1) / (2 * samples);
      plane.move(probe, x, y);
      table.setReal(r, c, noise2d(gradients, x, y));
    }
  }
  plane.remove(probe);
  plane.setField(4 * cells + 1, 4 * cells + 1, (x, y) => noise2d(gradients, x, y));
}

/** k / samples written out, 5 / 2 as "2.5" and 4 / 2 as "2". `samples` must divide 100. */
function label(k: number, samples: number): string {
  const whole = Math.floor(k / samples);
  const hundredths = Math.floor(((k % samples) * 100) / samples);
  if (hundredths === 0) {
    return String(whole);
  }
  return `${whole}.${Math.floor(hundredths / 10)}${hundredths % 10}`.replace(/0+$/, '');
}

interface Input {
  dimensions: number;
  cells: number;
  samples: number;
  octaves?: number;
  smooth?: boolean;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Gradient');
  t.legend('frontier', 'Line of the left gradient');
  t.legend('pivot', 'Line of the right gradient');
  const prng = new Prng(input.seed);
  const cells = input.cells;
  const samples = input.samples;
  if (input.dimensions === 1) {
    const plane = t.plane('noise', { x_min: 0, x_max: cells, y_min: -1, y_max: 1, x_label: 'x', y_label: 'noise' });
    const count = input.octaves ?? 1;
    const octaves: number[][] = [];
    for (let k = 0; k < count; k++) {
      const gradients: number[] = [];
      for (let g = 0; g < cells * 2 ** k + 1; g++) {
        gradients.push(2.0 * prng.nextDouble() - 1.0);
      }
      octaves.push(gradients);
    }
    let chart: TracedPlot | null = null;
    if (count > 1) {
      chart = t.plot('octaves', Array.from({ length: count }, (_, k) => `octave ${k + 1}`), 'x', 'noise');
    }
    perlin1d(plane, chart, octaves, samples, input.smooth ?? false);
  } else {
    const plane = t.plane('noise', { x_min: 0, x_max: cells, y_min: 0, y_max: cells });
    const gradients: [number, number][][] = [];
    for (let j = 0; j < cells + 1; j++) {
      const row: [number, number][] = [];
      for (let i = 0; i < cells + 1; i++) {
        const angle = TAU * prng.nextDouble();
        row.push([fmath.cos(angle), fmath.sin(angle)]);
      }
      gradients.push(row);
    }
    const n = cells * samples;
    const rows = Array.from({ length: n }, (_, r) => label(2 * (n - 1 - r) + 1, 2 * samples));
    const cols = Array.from({ length: n }, (_, c) => label(2 * c + 1, 2 * samples));
    const table = t.table('samples', rows, cols);
    perlin2d(plane, table, gradients, samples);
  }
}
