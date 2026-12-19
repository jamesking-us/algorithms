// Lagrange multipliers: minimise f(x, y) on the curve g(x, y) = 0 by Newton's method on the Lagrangian.
//
// At a constrained minimum the contour line of f through the point touches the constraint curve,
// so the two gradients are parallel: ∇f = λ·∇g for some number λ, the multiplier. Together with
// g = 0 that is three equations in x, y and λ. They say the Lagrangian L = f − λ·g is flat in all
// three directions, and Newton's method solves them: a 3-by-3 linear system per step.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const LN10 = 2.302585092994046;
const RING = 48; // corners of the polygons drawn for circles and ellipses
const ARROW = 0.25; // gradients are drawn this many times their length

// f = (x − a)² + stretch·(y − b)², from "objective": [a, b, stretch]: elliptical contour lines round (a, b).
// g = curve·(x² + y²) + u·x + v·y − w, from "constraint": [curve, u, v, w]: a circle, or a line if curve is 0.

/**
 * The square root by Newton's iteration, written out so that all four languages get the same digits.
 *
 * Starting above the root, each step at least halves the distance to it, and 60 steps are plenty
 * for the sizes met here. In your own code, call the library's sqrt.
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

function fValue(obj: number[], x: number, y: number): number {
  const [a, b, stretch] = obj;
  return (x - a) * (x - a) + stretch * (y - b) * (y - b);
}

function fGradient(obj: number[], x: number, y: number): [number, number] {
  const [a, b, stretch] = obj;
  return [2.0 * (x - a), 2.0 * stretch * (y - b)];
}

function gValue(con: number[], x: number, y: number): number {
  const [curve, u, v, w] = con;
  return curve * (x * x + y * y) + u * x + v * y - w;
}

function gGradient(con: number[], x: number, y: number): [number, number] {
  const [curve, u, v] = con;
  return [2.0 * curve * x + u, 2.0 * curve * y + v];
}

/** The determinant of a 3-by-3 matrix, expanded along the first row. */
function det3(m: number[][]): number {
  return (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
    - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
    + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]));
}

/** Solve m·d = rhs by Cramer's rule; null if m is singular. */
function solve3(m: number[][], rhs: number[]): number[] | null {
  const det = det3(m);
  if (det === 0.0) {
    return null;
  }
  const answer: number[] = [];
  for (let col = 0; col < 3; col++) {
    const swapped = m.map((row, r) => row.map((entry, c) => (c === col ? rhs[r] : entry)));
    answer.push(det3(swapped) / det);
  }
  return answer;
}

/** Points along g = 0: a circle, or a line long enough to cross the plane. */
function constraintCurve(plane: TracedPlane, con: number[], ring: [number, number][]): [number, number][] {
  const [curve, u, v, w] = con;
  if (curve !== 0.0) {
    const cx = -u / (2.0 * curve);
    const cy = -v / (2.0 * curve);
    const r = squareRoot(w / curve + cx * cx + cy * cy);
    return ring.map(([c, s]) => [cx + r * c, cy + r * s]);
  }
  // u·x + v·y = w: the point nearest the origin, then far along the line both ways.
  const n2 = u * u + v * v;
  const px = u * w / n2;
  const py = v * w / n2;
  const reach = (plane.xMax() - plane.xMin() + plane.yMax() - plane.yMin()) / squareRoot(n2);
  return [[px - reach * v, py + reach * u], [px + reach * v, py - reach * u]];
}

/** The contour line f = level: an ellipse round (a, b). */
function levelSet(obj: number[], level: number, ring: [number, number][]): [number, number][] {
  const [a, b, stretch] = obj;
  const rx = squareRoot(level);
  const ry = squareRoot(level / stretch);
  return ring.map(([c, s]) => [a + rx * c, b + ry * s]);
}

/** Newton's method on ∇L = 0, where L = f − λ·g. Returns x, y and λ. */
export function newtonLagrange(
  plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer, obj: number[], con: number[],
  start: number[], tolerance: number, maxSteps: number, ring: [number, number][],
): [number, number, number] {
  const curve = con[0];
  const stretch = obj[2];
  let [x, y] = start;
  // The first multiplier: the λ that brings λ·∇g closest to ∇f at the start (least squares).
  let [fx, fy] = fGradient(obj, x, y);
  let [gx, gy] = gGradient(con, x, y);
  const gg = gx * gx + gy * gy;
  let lam = gg > 0.0 ? (fx * gx + fy * gy) / gg : 0.0;
  const point = plane.add(x, y, 'x');
  plane.path('trail', [[x, y]], false, 'path');
  for (let step = 0; step <= maxSteps; step++) {
    [fx, fy] = fGradient(obj, x, y);
    [gx, gy] = gGradient(con, x, y);
    const g = gValue(con, x, y);
    // ∇L: how far from flat the Lagrangian is. All three parts are zero at a solution.
    const lx = fx - lam * gx;
    const ly = fy - lam * gy;
    table.setReal(0, 0, x);
    table.setReal(0, 1, y);
    table.setReal(0, 2, lam);
    table.setReal(1, 0, lx);
    table.setReal(1, 1, ly);
    table.setReal(1, 2, -g);
    plane.path('level set of f', levelSet(obj, fValue(obj, x, y), ring), true, 'frontier');
    plane.path('∇f', [[x, y], [x + ARROW * fx, y + ARROW * fy]], false, 'active');
    plane.path('λ·∇g', [[x, y], [x + ARROW * lam * gx, y + ARROW * lam * gy]], false, 'pivot');
    t.set('∇f × ∇g', fx * gy - fy * gx);
    const residual = lx * lx + ly * ly + g * g;
    chart.add('residual', step, fmath.log(Math.max(residual, 1e-32)) / (2.0 * LN10));
    if (residual < tolerance * tolerance) {
      t.set('steps', step);
      // Second-order check: is f curving up or down along the constraint? Walk along its tangent.
      const tx = -gy;
      const ty = gx;
      const bend = 2.0 * (1.0 - lam * curve) * tx * tx + 2.0 * (stretch - lam * curve) * ty * ty;
      if (bend > 0) {
        plane.mark(point, 'done');
        t.note('∇f = λ·∇g and g = 0, and f curves up along the constraint: a constrained minimum');
      } else {
        plane.mark(point, 'rejected');
        t.note('∇f = λ·∇g and g = 0, but f curves down along the constraint: this is not a minimum');
      }
      return [x, y, lam];
    }
    if (step === maxSteps) {
      break;
    }
    t.set('step', step + 1);
    // The Jacobian of (Lx, Ly, −g) with respect to (x, y, λ).
    const jacobian = [
      [2.0 - lam * 2.0 * curve, 0.0, -gx],
      [0.0, 2.0 * stretch - lam * 2.0 * curve, -gy],
      [-gx, -gy, 0.0],
    ];
    const d = solve3(jacobian, [-lx, -ly, g]);
    if (d === null) {
      t.note('The Newton system is singular here: stop');
      return [x, y, lam];
    }
    [x, y, lam] = [x + d[0], y + d[1], lam + d[2]];
    if (!(plane.xMin() <= x && x <= plane.xMax() && plane.yMin() <= y && y <= plane.yMax())) {
      t.note('Newton\'s step has left the map: this start is too far from a solution');
      return [x, y, lam];
    }
    plane.move(point, x, y);
    plane.extend('trail', x, y);
  }
  t.note(`Reached the steps limit, ${maxSteps}`);
  return [x, y, lam];
}

interface Input {
  objective: number[];
  constraint: number[];
  plane: PlaneSpec;
  start: number[];
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const obj = input.objective;
  const con = input.constraint;
  const plane = t.plane('landscape', input.plane);
  plane.setField(41, 41, (x, y) => fValue(obj, x, y));
  const ring: [number, number][] = [];
  for (let k = 0; k < RING; k++) {
    ring.push([fmath.cos(2.0 * fmath.PI * k / RING), fmath.sin(2.0 * fmath.PI * k / RING)]);
  }
  t.legend('tree', 'Constraint g = 0');
  t.legend('frontier', 'Contour line of f');
  t.legend('active', '∇f');
  t.legend('pivot', 'λ·∇g');
  t.legend('done', 'Constrained minimum');
  t.legend('rejected', 'Not a minimum');
  plane.path('g = 0', constraintCurve(plane, con, ring), con[0] !== 0.0, 'tree');
  const centre = plane.add(obj[0], obj[1], 'lowest f', 'diamond');
  plane.mark(centre, 'target');
  const table = t.table('Newton on the Lagrangian', ['x, y, λ', '∇L'], ['x', 'y', 'λ']);
  const chart = t.plot('residual', ['residual'], 'step', 'log₁₀ of |∇L|');
  newtonLagrange(plane, table, chart, t, obj, con, input.start, input.tolerance, input.max_steps, ring);
}
