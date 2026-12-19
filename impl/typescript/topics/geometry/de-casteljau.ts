// De Casteljau's algorithm: a point of a Bezier curve by repeated linear interpolation.
//
// For a parameter t between 0 and 1, replace each pair of neighbouring control points by the
// point a fraction t of the way from the first to the second. That leaves one point fewer. Do it
// again with the new points, and again, until one point is left: it is the curve's point at t.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

const LEVELS = ['frontier', 'active', 'pivot', 'visited', 'target']; // the colour of each level of the construction
const LETTERS = 'QRSTUVWXYZ'; // the name of each level's points: Q0, Q1, ... then R0, R1, ...; the last point is B

/** The number a fraction t of the way from a to b. */
function lerp(a: number, b: number, t: number): number {
  return (1 - t) * a + t * b;
}

/** The curve's point at t, drawing the construction: each level of interpolated points and the lines through them. */
function deCasteljau(plane: TracedPlane, tValue: number, control: number[]): [number, number] {
  let level = control;
  const made: number[] = [];
  let depth = 0;
  while (level.length > 1) {
    depth++;
    const below: number[] = [];
    for (let i = 0; i < level.length - 1; i++) {
      plane.pair(level[i], level[i + 1]);
      const x = lerp(plane.x(level[i]), plane.x(level[i + 1]), tValue);
      const y = lerp(plane.y(level[i]), plane.y(level[i + 1]), tValue);
      if (level.length === 2) {
        below.push(plane.add(x, y, 'B', 'diamond'));
      } else {
        below.push(plane.add(x, y, `${LETTERS[(depth - 1) % LETTERS.length]}${i}`));
      }
    }
    made.push(...below);
    if (below.length > 1) {
      plane.markAll(below, LEVELS[(depth - 1) % LEVELS.length]);
      plane.path(
        `level ${depth}`,
        below.map((p): [number, number] => [plane.x(p), plane.y(p)]),
        false,
        LEVELS[(depth - 1) % LEVELS.length],
      );
    }
    level = below;
  }
  const point = level[0];
  plane.mark(point, 'path');
  const x = plane.x(point);
  const y = plane.y(point);
  // Clear the construction away before the next t.
  plane.removeAll(made);
  for (let d = 1; d < depth; d++) {
    plane.path(`level ${d}`, []);
  }
  return [x, y];
}

/** The curve at t = 0, 1/steps, 2/steps, ..., 1. */
function traceCurve(plane: TracedPlane, t: Tracer, control: number[], steps: number): [number, number][] {
  const curve: [number, number][] = [];
  for (let k = 0; k <= steps; k++) {
    const tValue = k / steps;
    t.set('t', tValue);
    const [x, y] = deCasteljau(plane, tValue, control);
    curve.push([x, y]);
    if (k === 0) {
      plane.path('curve', curve, false, 'done');
    } else {
      plane.extend('curve', x, y);
    }
  }
  return curve;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  steps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('tree', 'Control polygon');
  t.legend('frontier', 'Level 1');
  t.legend('active', 'Level 2');
  t.legend('pivot', 'Level 3');
  t.legend('visited', 'Level 4');
  t.legend('path', 'Point on the curve');
  t.legend('done', 'Curve');
  const plane = t.plane('plane', input.plane);
  const control = input.points.map(([x, y], i) => plane.add(x, y, `P${i}`));
  plane.path('control polygon', control.map((p): [number, number] => [plane.x(p), plane.y(p)]), false, 'tree');
  traceCurve(plane, t, control, input.steps);
}
