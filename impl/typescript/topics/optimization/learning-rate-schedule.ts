// Warm-up and learning-rate schedules: the same optimiser and the same peak rate, with the rate changed over time.
//
// Gradient descent with momentum walks down a valley whose walls are steep where the walk starts and gentle
// near the bottom. Every slope it measures has noise added, as a slope measured on a small batch of data has.
// Each schedule is run from the same start with the same noise: constant, warm-up (the rate climbs from zero),
// warm-up then cosine decay (it then falls back to zero), and step decay (it is cut at fixed steps).
import { Prng, fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

// A surface is [cx, cy, a, b, q]. With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + q·dy⁴:
// a long valley along x whose walls (the dy⁴ term) get steeper the further out you are.
type Surface = number[];

// The trail of each schedule is drawn in the colour its line has on the charts.
const TRAIL_COLOURS = ['tree', 'active', 'done', 'pivot'];

/** The function to minimise. Lower is better. */
function value(surface: Surface, x: number, y: number): number {
  const [cx, cy, a, b, q] = surface;
  const dx = x - cx;
  const dy = y - cy;
  return a * dx * dx + b * dy * dy + q * dy * dy * dy * dy;
}

/** The slope at a position: how fast the value rises along x and along y. */
function gradient(surface: Surface, x: number, y: number): [number, number] {
  const [cx, cy, a, b, q] = surface;
  const dx = x - cx;
  const dy = y - cy;
  return [2.0 * a * dx, 2.0 * b * dy + 4.0 * q * dy * dy * dy];
}

/** The learning rate a schedule gives at a step (steps are numbered from 1). */
function rateAt(schedule: string, step: number, steps: number, peak: number, warmup: number): number {
  if (schedule === 'constant') {
    return peak;
  }
  if (schedule === 'step decay') {
    // Cut to 30% at one third of the run and again at two thirds.
    if (3 * step > 2 * steps) {
      return peak * 0.09;
    }
    if (3 * step > steps) {
      return peak * 0.3;
    }
    return peak;
  }
  if (step <= warmup) {
    return peak * step / warmup; // climbing in equal steps to the peak
  }
  if (schedule === 'warm-up') {
    return peak;
  }
  // "warm-up + cosine": half a cosine wave from the peak down to zero at the last step.
  const progress = (step - warmup) / (steps - warmup);
  return peak * 0.5 * (1.0 + fmath.cos(fmath.PI * progress));
}

/**
 * Whether a step's rate goes on the chart: the first and last steps, both ends of every flat stretch,
 * a peak, and every `every`-th step of a slope. That is enough to draw each schedule's true shape.
 */
function isDrawn(schedule: string, step: number, steps: number, peak: number, warmup: number, every: number): boolean {
  if (step === 1 || step === steps) {
    return true;
  }
  const here = rateAt(schedule, step, steps, peak, warmup);
  const before = rateAt(schedule, step - 1, steps, peak, warmup);
  const after = rateAt(schedule, step + 1, steps, peak, warmup);
  if (here === before && here === after) {
    return false;
  }
  if (here === before || here === after) {
    return true;
  }
  if (here > before && here > after) {
    return true;
  }
  return step % every === 0;
}

/** One run of gradient descent with momentum. */
class Walker {
  x: number;
  y: number;
  vx = 0.0;
  vy = 0.0;
  momentum: number;

  constructor(x: number, y: number, momentum: number) {
    this.x = x;
    this.y = y;
    this.momentum = momentum;
  }

  step(gx: number, gy: number, rate: number, plane: TracedPlane): void {
    this.vx = this.momentum * this.vx - rate * gx;
    this.vy = this.momentum * this.vy - rate * gy;
    // A step that would leave the map stops at its edge.
    this.x = clamp(this.x + this.vx, plane.xMin(), plane.xMax());
    this.y = clamp(this.y + this.vy, plane.yMin(), plane.yMax());
  }
}

function clamp(value: number, low: number, high: number): number {
  return value < low ? low : value > high ? high : value;
}

/** A value in thousandths, rounded, so that small values can be read. */
function perMille(x: number): number {
  return Math.trunc(x * 1000.0 + 0.5);
}

interface Input {
  surface: Surface;
  schedules: string[];
  steps: number;
  peak: number;
  warmup: number;
  every: number;
  seed: number;
  noise: number;
  plane: PlaneSpec;
  start: [number, number];
  momentum: number;
}

export function run(input: Input, t: Tracer): void {
  const surface = input.surface;
  const schedules = input.schedules;
  const steps = input.steps;
  const peak = input.peak;
  const warmup = input.warmup;
  const every = input.every;
  const prng = new Prng(input.seed);
  // The same noise for every schedule: one pair of numbers per step.
  const noise: [number, number][] = [];
  for (let i = 0; i < steps; i++) {
    const nx = prng.nextGaussian();
    const ny = prng.nextGaussian();
    noise.push([input.noise * nx, input.noise * ny]);
  }

  const plane = t.plane('valley', input.plane);
  plane.setField(33, 33, (x, y) => value(surface, x, y));
  const rates = t.plot('rate', schedules, 'step', 'learning rate');
  t.set('peak rate', peak);
  // What each schedule will do to the rate, drawn in full before any walk starts.
  for (const name of schedules) {
    for (let step = 1; step <= steps; step++) {
      if (isDrawn(name, step, steps, peak, warmup, every)) {
        rates.add(name, step, rateAt(name, step, steps, peak, warmup));
      }
    }
  }
  const chart = t.plot('value', schedules, 'step', 'value');

  const count = schedules.length;
  const walkers: Walker[] = [];
  const points: number[] = [];
  for (let k = 0; k < count; k++) {
    const walker = new Walker(input.start[0], input.start[1], input.momentum);
    const point = plane.add(walker.x, walker.y, schedules[k]);
    plane.group(point, k);
    plane.path(schedules[k], [[walker.x, walker.y]], false, TRAIL_COLOURS[k % 4]);
    chart.add(schedules[k], 0, value(surface, walker.x, walker.y));
    walkers.push(walker);
    points.push(point);
  }

  const tail = steps >= 5 ? Math.floor(steps / 5) : 1; // the last fifth of the run, where a good schedule has settled
  const tailTotal = new Array<number>(count).fill(0.0);
  const worst = new Array<number>(count).fill(0.0); // the highest value each run reaches after the start
  for (let step = 1; step <= steps; step++) {
    const shown = step % every === 0 || step === steps;
    if (shown) {
      t.set('step', step);
    }
    for (let k = 0; k < count; k++) {
      const walker = walkers[k];
      const rate = rateAt(schedules[k], step, steps, peak, warmup);
      const [gx, gy] = gradient(surface, walker.x, walker.y);
      walker.step(gx + noise[step - 1][0], gy + noise[step - 1][1], rate, plane);
      const height = value(surface, walker.x, walker.y);
      if (height > worst[k]) {
        worst[k] = height;
      }
      if (step > steps - tail) {
        tailTotal[k] += height;
      }
      if (shown) {
        plane.move(points[k], walker.x, walker.y);
        plane.extend(schedules[k], walker.x, walker.y);
        chart.add(schedules[k], step, height);
      }
    }
  }

  const startHeight = value(surface, input.start[0], input.start[1]);
  for (let k = 0; k < count; k++) {
    t.set(schedules[k] + ': highest value x 1000', perMille(worst[k]));
    t.set(schedules[k] + ': mean value at the end x 1000', perMille(tailTotal[k] / tail));
  }
  // A run is "thrown" if it ever climbs to more than twice the value it started at.
  const threw: string[] = [];
  const kept: string[] = [];
  let explained = true; // whether every thrown run started at the peak rate and every other run started below it
  for (let k = 0; k < count; k++) {
    const atPeak = rateAt(schedules[k], 1, steps, peak, warmup) === peak;
    if (worst[k] > 2.0 * startHeight) {
      threw.push(schedules[k]);
      explained = explained && atPeak;
    } else {
      kept.push(schedules[k]);
      explained = explained && !atPeak;
    }
  }
  if (threw.length > 0 && kept.length > 0 && explained) {
    t.note(`Starting at the peak rate, the first steps overshoot the steep walls (${threw.join(', ')}); starting small, they do not (${kept.join(', ')})`);
  } else if (threw.length > 0 && kept.length > 0) {
    t.note(`Thrown to more than twice the starting value: ${threw.join(', ')}. Not thrown: ${kept.join(', ')}`);
  } else if (threw.length > 0) {
    t.note('Every run here is thrown to more than twice its starting value');
  } else {
    t.note('No run is thrown above twice its starting value');
  }
  let best = 0;
  for (let k = 0; k < count; k++) {
    if (tailTotal[k] < tailTotal[best]) {
      best = k;
    }
  }
  if (count > 1) {
    t.note(`Over the last ${tail} steps, ${schedules[best]} stays lowest: ${perMille(tailTotal[best] / tail)} thousandths on average`);
  }
}
