// CORDIC: compute the cosine and sine of an angle with nothing but shifts, additions and a small table.
//
// Rotate the vector (1, 0) towards the angle in steps of ±atan(2^−i), for i = 0, 1, 2, ... A rotation by
// atan(2^−i) multiplies by cos(atan(2^−i)) and adds 2^−i times the swapped vector; leave out the cosine
// factor and what remains is a shift and an add. Each step turns whichever way reduces the angle still
// to go. The steps skipped the same factor every time, so at the end the vector is too long by a known
// gain, 1/K ≈ 1.6468, and one multiplication by K puts it back on the unit circle.
//
// Numbers are fixed point, as in hardware: whole numbers in units of 2^−16.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const BITS = 16;
const ONE = 1 << BITS; // 1.0 in fixed point
// atan(2^−i) in units of 2^−16 radians, for i = 0 .. 15: the table a CORDIC unit keeps in ROM.
const ANGLES = [51472, 30386, 16055, 8150, 4091, 2047, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2];
const QUARTER_TURN = 102944; // π/2 in units of 2^−16
// The columns of the steps table.
const ATAN = 0;
const D = 1;
const X = 2;
const Y = 3;
const LEFT = 4;

/**
 * The square root by Newton's iteration.
 *
 * Written out, with a fixed number of steps, so that all four languages of this site compute
 * exactly the same digits. In your own code, call the library's sqrt.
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

/** K = the product of cos(atan(2^−i)) = 1/√(1 + 2^−2i) over the steps, in fixed point. */
function gain(steps: number): number {
  let k = 1.0;
  let scale = 1.0;
  for (let i = 0; i < steps; i++) {
    k /= squareRoot(1.0 + scale * scale);
    scale /= 2.0;
  }
  return Math.trunc(k * ONE + 0.5);
}

/** A fixed-point angle in radians, in degrees. */
function degrees(angle: number): number {
  return angle / ONE * 180.0 / fmath.PI;
}

/**
 * Return [cos, sin] of the fixed-point angle, in fixed point. |angle| must be at most π.
 *
 * With prescale the vector starts at (K, 0) instead of (1, 0), as in hardware, and comes out the right
 * length without the final multiplication.
 */
function cordic(angle: number, steps: number, prescale: boolean, table: TracedGrid, plane: TracedPlane, chart: TracedPlot,
  t: Tracer): [number, number] {
  const k = gain(steps);
  t.set('K', k / ONE);
  let x = prescale ? k : ONE;
  let y = 0;
  let z = angle; // the angle still to turn
  // The steps can turn at most about 99.9°: reach the rest of the circle with an exact quarter turn first.
  if (z > QUARTER_TURN) {
    [x, y] = [-y, x];
    z -= QUARTER_TURN;
    t.note('More than 90° to go: turn a quarter first, which only swaps x and y');
  } else if (z < -QUARTER_TURN) {
    [x, y] = [y, -x];
    z += QUARTER_TURN;
    t.note('More than 90° the other way: turn a quarter first, which only swaps x and y');
  }
  let tip = plane.add(x / ONE, y / ONE, 'start');
  plane.path('vector', [[0.0, 0.0], [x / ONE, y / ONE]], false, 'active');
  chart.add('angle left', 0, degrees(z));
  for (let i = 0; i < steps; i++) {
    const d = z >= 0 ? 1 : -1; // turn towards the target
    table.setReal(i, ATAN, degrees(ANGLES[i]));
    table.set(i, D, d);
    [x, y] = [x - d * (y >> i), y + d * (x >> i)]; // rotate by d·atan(2^−i) and stretch by √(1 + 2^−2i)
    z -= d * ANGLES[i];
    table.setReal(i, X, x / ONE);
    table.setReal(i, Y, y / ONE);
    table.setReal(i, LEFT, degrees(z));
    chart.add('angle left', i + 1, degrees(z));
    plane.mark(tip, 'visited');
    tip = plane.add(x / ONE, y / ONE, String(i + 1));
    plane.path('vector', [[0.0, 0.0], [x / ONE, y / ONE]], false, 'active');
  }
  if (!prescale) {
    t.set('length', squareRoot((x / ONE) * (x / ONE) + (y / ONE) * (y / ONE)));
    // Undo the stretching of all the steps at once. The product passes 32 bits, so the shift by BITS is a
    // division by ONE, rounded down as >> rounds.
    x = Math.floor((x * k) / ONE);
    y = Math.floor((y * k) / ONE);
    t.note('Multiply by K to undo the stretch of every step: the vector returns to the unit circle');
  } else {
    t.note('The vector started K long, so the stretch of the steps has brought it to the unit circle');
  }
  plane.mark(tip, 'visited');
  tip = plane.add(x / ONE, y / ONE, 'cos, sin', 'diamond');
  plane.mark(tip, 'path');
  plane.path('vector', [[0.0, 0.0], [x / ONE, y / ONE]], false, 'path');
  t.set('cos', x / ONE);
  t.set('sin', y / ONE);
  return [x, y];
}

/** Points around the circle of radius 1, where the answer lies. */
function unitCircle(segments: number): [number, number][] {
  const circle: [number, number][] = [];
  for (let k = 0; k < segments; k++) {
    const angle = 2.0 * fmath.PI * k / segments;
    circle.push([fmath.cos(angle), fmath.sin(angle)]);
  }
  return circle;
}

interface Input {
  steps: number;
  degrees: number;
  plane: PlaneSpec;
  prescale?: boolean;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Vector');
  t.legend('path', 'Result');
  const steps = input.steps;
  const radians = input.degrees * fmath.PI / 180.0;
  const angle = radians >= 0 ? Math.trunc(radians * ONE + 0.5) : -Math.trunc(-radians * ONE + 0.5);
  t.set('angle', input.degrees);
  const plane = t.plane('rotation', input.plane);
  plane.path('unit circle', unitCircle(48), true);
  plane.path('target', [[0.0, 0.0], [1.2 * fmath.cos(radians), 1.2 * fmath.sin(radians)]]);
  const rowLabels: string[] = [];
  for (let i = 0; i < steps; i++) {
    rowLabels.push(String(i));
  }
  const table = t.table('steps', rowLabels, ['atan 2^-i (°)', 'd', 'x', 'y', 'angle left (°)']);
  const chart = t.plot('angle', ['angle left'], 'step', 'degrees');
  cordic(angle, steps, input.prescale ?? false, table, plane, chart, t);
}
