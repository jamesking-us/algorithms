// Fourier epicycles: redraw a closed outline with a chain of rotating circles.
//
// Read the outline's n points as complex numbers z = x + iy and take their discrete Fourier transform by
// the direct sum. Coefficient c_k is a circle: its size is the radius, its angle is where the radius
// starts, and k is how many times it turns while the outline is traced once (backwards for the upper half
// of the k). Joined tip to tail and all turning at once, the n circles pass through every point. Keeping
// only the largest few gives the closest outline that so few circles can draw.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const TAU = 6.283185307179586;
const ROWS = 8; // how many of the largest circles the table lists
// Its columns.
const TURNS = 0;
const RADIUS = 1;

/**
 * The square root by Newton's iteration, written out so that all four languages get the same digits.
 *
 * Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
 * sizes met here. In your own code, call the library's sqrt.
 */
function squareRoot(value: number): number {
  if (value <= 0.0) {
    return 0.0;
  }
  let root = (value + 1.0) / 2.0; // never below the true root
  for (let i = 0; i < 60; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

/** A number that is not negative, to two decimal places. */
function twoPlaces(value: number): string {
  const hundredths = Math.trunc(value * 100.0 + 0.5);
  return `${Math.floor(hundredths / 100)}.${Math.floor(hundredths / 10) % 10}${hundredths % 10}`;
}

/** The transform of an outline, and the circles it stands for, largest first. */
class Epicycles {
  xs: number[];
  ys: number[];
  n: number;
  re: number[] = [];
  im: number[] = [];
  order: number[];

  constructor(xs: number[], ys: number[]) {
    this.xs = xs;
    this.ys = ys;
    this.n = xs.length;
    this.transform();
    // The circles in order of size. Coefficient 0 does not turn: it is the centre everything hangs from.
    this.order = [];
    for (let k = 1; k < this.n; k++) {
      this.order.push(k);
    }
    this.order.sort((a, b) => {
      const sa = this.size2(a);
      const sb = this.size2(b);
      if (sa !== sb) {
        return sa > sb ? -1 : 1;
      }
      return a - b;
    });
  }

  /** c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n), for every k. */
  transform(): void {
    const n = this.n;
    for (let k = 0; k < n; k++) {
      let sumRe = 0.0;
      let sumIm = 0.0;
      for (let j = 0; j < n; j++) {
        const angle = TAU * (k * j % n) / n;
        const c = fmath.cos(angle);
        const s = fmath.sin(angle);
        sumRe += this.xs[j] * c + this.ys[j] * s; // (x + iy)(c - is)
        sumIm += this.ys[j] * c - this.xs[j] * s;
      }
      this.re.push(sumRe / n);
      this.im.push(sumIm / n);
    }
  }

  /** The squared radius of circle k. */
  size2(k: number): number {
    return this.re[k] * this.re[k] + this.im[k] * this.im[k];
  }

  /** How often circle k turns per trip round the outline: the upper half of the k turn backwards. */
  turns(k: number): number {
    return k <= Math.floor(this.n / 2) ? k : k - this.n;
  }

  /**
   * The joints of the chain of the largest `circles` circles, `step` of `steps` of the way round:
   * the centre, then the end of each radius in turn. The last joint is the pen.
   */
  chain(circles: number, step: number, steps: number): [number, number][] {
    let x = this.re[0];
    let y = this.im[0];
    const joints: [number, number][] = [[x, y]];
    for (const k of this.order.slice(0, circles)) {
      const turns = this.turns(k);
      const angle = TAU * (Math.abs(turns) * step % steps) / steps;
      const c = fmath.cos(angle);
      const s = turns >= 0 ? fmath.sin(angle) : -fmath.sin(angle);
      x += this.re[k] * c - this.im[k] * s; // (re + i im)(c + is)
      y += this.re[k] * s + this.im[k] * c;
      joints.push([x, y]);
    }
    return joints;
  }

  /** The root-mean-square distance from the outline's points to where the pen is at their moments. */
  error(circles: number): number {
    let total = 0.0;
    for (let j = 0; j < this.n; j++) {
      const joints = this.chain(circles, j, this.n);
      const [x, y] = joints[joints.length - 1];
      total += (x - this.xs[j]) * (x - this.xs[j]) + (y - this.ys[j]) * (y - this.ys[j]);
    }
    return squareRoot(total / this.n);
  }
}

/** How far (x, y) lies outside the smallest upright box round the outline; 0 if it is inside. */
function outside(xs: number[], ys: number[], x: number, y: number): number {
  let over = 0.0;
  for (const gap of [Math.min(...xs) - x, x - Math.max(...xs), Math.min(...ys) - y, y - Math.max(...ys)]) {
    if (gap > over) {
      over = gap;
    }
  }
  return over;
}

/**
 * Turn the chain once, drawing it every few steps and the pen's path at every step.
 * Returns how far the pen strays outside the outline's box.
 */
function draw(epicycles: Epicycles, circles: number, steps: number, armEvery: number, plane: TracedPlane): number {
  plane.path('pen', [], false, 'path');
  let strayed = 0.0;
  for (let step = 0; step <= steps; step++) {
    const joints = epicycles.chain(circles, step % steps, steps);
    if (step % armEvery === 0) {
      plane.path('chain', joints, false, 'active');
    }
    const [x, y] = joints[joints.length - 1];
    plane.extend('pen', x, y);
    const over = outside(epicycles.xs, epicycles.ys, x, y);
    if (over > strayed) {
      strayed = over;
    }
  }
  return strayed;
}

interface Input {
  points: [number, number][];
  plane: PlaneSpec;
  circles: number[];
  steps: number;
  arm_every: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Chain of radii');
  t.legend('path', 'Path of the pen');
  t.legend('done', 'Circle in use');
  const xs = input.points.map((p) => p[0]);
  const ys = input.points.map((p) => p[1]);
  const plane = t.plane('drawing', input.plane);
  plane.path('outline', xs.map((x, i): [number, number] => [x, ys[i]]), true);
  const epicycles = new Epicycles(xs, ys);
  const rows = Math.min(ROWS, xs.length - 1);
  const rowLabels: string[] = [];
  for (let i = 0; i < rows; i++) {
    rowLabels.push(String(i + 1));
  }
  const table: TracedGrid = t.table('circles', rowLabels, ['turns', 'radius']);
  const chart: TracedPlot = t.plot('error', ['rms error'], 'circles', 'distance');
  t.set('points', xs.length);
  for (let i = 0; i < rows; i++) {
    const k = epicycles.order[i];
    table.set(i, TURNS, epicycles.turns(k));
    const radius = squareRoot(epicycles.size2(k));
    table.setReal(i, RADIUS, Math.trunc(radius * 100.0 + 0.5) / 100.0); // to two places
  }
  chart.add('rms error', 0, epicycles.error(0));
  let used = 0;
  for (const circles of input.circles) {
    t.set('circles', circles);
    for (let i = used; i < Math.min(circles, rows); i++) {
      table.mark(i, TURNS, 'done');
    }
    for (let i = Math.min(circles, rows); i < used; i++) {
      table.mark(i, TURNS, 'idle');
    }
    used = Math.min(circles, rows);
    const strayed = draw(epicycles, circles, input.steps, input.arm_every, plane);
    chart.add('rms error', circles, epicycles.error(circles));
    t.set("furthest outside the outline's box", twoPlaces(strayed));
  }
}
