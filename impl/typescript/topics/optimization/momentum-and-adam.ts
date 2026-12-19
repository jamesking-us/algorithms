// Momentum and Adam: gradient descent that remembers its earlier steps, raced against the plain kind.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// A surface is [cx, cy, a, b, q]. With dx and dy measured from (cx, cy),
// f = a·dx² + b·dy² + q·dy⁴. Positive a and b make a bowl. A negative b with a positive q
// makes a saddle: a ridge along dy = 0 with a trough on either side of it.
type Surface = number[];

// The trail of each method is drawn in the colour its line has on the chart.
const TRAIL_COLOURS = ['tree', 'active', 'done'];

/** The function to minimise. Lower is better. */
function value(surface: Surface, x: number, y: number): number {
  const [cx, cy, a, b, q] = surface;
  const dx = x - cx;
  const dy = y - cy;
  return a * dx * dx + b * dy * dy + q * dy * dy * dy * dy;
}

/** The slope at a position: how fast the value rises along x and along y. It points uphill. */
function gradient(surface: Surface, x: number, y: number): [number, number] {
  const [cx, cy, a, b, q] = surface;
  const dx = x - cx;
  const dy = y - cy;
  return [2.0 * a * dx, 2.0 * b * dy + 4.0 * q * dy * dy * dy];
}

/** A way of turning the slope into a step. */
interface Method {
  step(gx: number, gy: number): [number, number];
}

/** Plain gradient descent: every step is the rate times the gradient, downhill. */
class Plain implements Method {
  rate: number;

  constructor(rate: number) {
    this.rate = rate;
  }

  step(gx: number, gy: number): [number, number] {
    return [-this.rate * gx, -this.rate * gy];
  }
}

/** Gradient descent with a velocity: each step keeps a fraction of the step before it. */
class Momentum implements Method {
  rate: number;
  keep: number;
  vx = 0.0;
  vy = 0.0;

  constructor(rate: number, keep: number) {
    this.rate = rate;
    this.keep = keep;
  }

  step(gx: number, gy: number): [number, number] {
    // Slopes that keep their sign add up; slopes that keep changing sign cancel.
    this.vx = this.keep * this.vx - this.rate * gx;
    this.vy = this.keep * this.vy - this.rate * gy;
    return [this.vx, this.vy];
  }
}

/** Adam: for each coordinate, a running mean of the slope divided by its typical size. */
class Adam implements Method {
  rate: number;
  beta1: number;
  beta2: number;
  epsilon: number;
  mean = [0.0, 0.0]; // running mean of each slope
  square = [0.0, 0.0]; // running mean of each slope squared
  weight1 = 1.0; // beta1 to the power of the number of steps taken
  weight2 = 1.0; // beta2 to the same power

  constructor(rate: number, beta1: number, beta2: number, epsilon: number) {
    this.rate = rate;
    this.beta1 = beta1;
    this.beta2 = beta2;
    this.epsilon = epsilon;
  }

  step(gx: number, gy: number): [number, number] {
    this.weight1 *= this.beta1;
    this.weight2 *= this.beta2;
    const move = [0.0, 0.0];
    [gx, gy].forEach((slope, k) => {
      this.mean[k] = this.beta1 * this.mean[k] + (1.0 - this.beta1) * slope;
      this.square[k] = this.beta2 * this.square[k] + (1.0 - this.beta2) * slope * slope;
      // Both means start at zero, which drags them low at first. Dividing by one
      // minus the weight undoes exactly that.
      const mean = this.mean[k] / (1.0 - this.weight1);
      const square = this.square[k] / (1.0 - this.weight2);
      move[k] = -this.rate * mean / (Math.sqrt(square) + this.epsilon);
    });
    return [move[0], move[1]];
  }
}

/**
 * Run every method from the same start, one step each in turn. Return where each one ends.
 *
 * A method has settled, and takes no more steps, once the slope where it stands is below the tolerance.
 */
export function race(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, surface: Surface, start: [number, number],
  names: string[], methods: Method[], tolerance: number, maxSteps: number,
): [number, number][] {
  const count = methods.length;
  const xs = new Array<number>(count).fill(start[0]);
  const ys = new Array<number>(count).fill(start[1]);
  const settled = new Array<boolean>(count).fill(false);
  const points: number[] = [];
  for (let k = 0; k < count; k++) {
    const point = plane.add(xs[k], ys[k], names[k]);
    plane.group(point, k);
    plane.path(names[k] + ' trail', [[xs[k], ys[k]]], false, TRAIL_COLOURS[k % 3]);
    chart.add(names[k], 0, value(surface, xs[k], ys[k]));
    points.push(point);
  }

  let running = count;
  for (let step = 1; step <= maxSteps; step++) {
    if (running === 0) {
      break;
    }
    t.set('step', step);
    for (let k = 0; k < count; k++) {
      if (settled[k]) {
        continue;
      }
      const [gx, gy] = gradient(surface, xs[k], ys[k]);
      if (Math.sqrt(gx * gx + gy * gy) < tolerance) {
        settled[k] = true;
        running -= 1;
        t.set(names[k] + ' settled after', step - 1);
        continue;
      }

      const [dx, dy] = methods[k].step(gx, gy);
      // A step that would leave the map stops at its edge.
      xs[k] = Math.min(Math.max(xs[k] + dx, plane.xMin()), plane.xMax());
      ys[k] = Math.min(Math.max(ys[k] + dy, plane.yMin()), plane.yMax());
      plane.move(points[k], xs[k], ys[k]);
      plane.extend(names[k] + ' trail', xs[k], ys[k]);
      chart.add(names[k], step, value(surface, xs[k], ys[k]));
    }
  }

  return xs.map((x, k) => [x, ys[k]]);
}

interface Input {
  surface: Surface;
  plane: PlaneSpec;
  start: [number, number];
  rate: number;
  momentum: number;
  adam_rate: number;
  beta1: number;
  beta2: number;
  epsilon: number;
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const surface = input.surface;
  const plane = t.plane('landscape', input.plane);
  plane.setField(33, 33, (x, y) => value(surface, x, y));
  t.note('Lower is better: all three methods start together and look for the lowest ground');
  const names = ['plain', 'momentum', 'Adam'];
  const chart = t.plot('value', names, 'step', 'value');
  const methods: Method[] = [
    new Plain(input.rate),
    new Momentum(input.rate, input.momentum),
    new Adam(input.adam_rate, input.beta1, input.beta2, input.epsilon),
  ];
  race(
    plane, chart, t, surface, [input.start[0], input.start[1]], names, methods,
    input.tolerance, input.max_steps,
  );
}
