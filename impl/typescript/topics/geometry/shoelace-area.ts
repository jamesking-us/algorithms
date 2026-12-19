// The shoelace formula: the signed area of a polygon from the cross products of its corners.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/**
 * Return twice the signed area of the polygon with corners (xs[i], ys[i]), listed in order.
 *
 * Positive when the corners run counter-clockwise, negative when they run clockwise. Each edge
 * adds x * next y - next x * y: twice the signed area of the triangle from the origin to that edge.
 */
function shoelace(plane: TracedPlane, t: Tracer, table: TracedGrid, xs: number[], ys: number[]): number {
  const n = xs.length;
  let total = 0;
  for (let i = 0; i < n; i++) {
    const j = (i + 1) % n;
    plane.pair(i, j);
    const down = xs[i] * ys[j]; // one lace of the shoe: x times the next y
    const up = xs[j] * ys[i]; // the other lace: the next x times y
    const term = down - up;
    total += term;
    // The triangle from the origin to this edge counts with a plus when the edge goes
    // counter-clockwise around the origin, and with a minus when it goes clockwise.
    const triangle: [number, number][] = [[0, 0], [xs[i], ys[i]], [xs[j], ys[j]]];
    plane.path('triangle', triangle, true, term >= 0 ? 'done' : 'rejected');
    table.set(i, 2, down);
    table.set(i, 3, up);
    table.set(i, 4, term);
    table.set(i, 5, total);
    t.set('twice the area', total);
  }
  plane.path('triangle', []);
  return total;
}

interface Input {
  plane: PlaneSpec;
  polygon: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Adds area');
  t.legend('rejected', 'Takes area away');
  const plane = t.plane('plane', input.plane);
  const xs = input.polygon.map(([x]) => x);
  const ys = input.polygon.map(([, y]) => y);
  const names = xs.map((_, i) => name(i));
  for (let i = 0; i < xs.length; i++) {
    plane.add(xs[i], ys[i], names[i]);
  }
  plane.add(0, 0, 'O', 'diamond');
  plane.path('polygon', xs.map((x, i): [number, number] => [x, ys[i]]), true);
  const table = t.table('terms', names, ['x', 'y', 'x × next y', 'next x × y', 'term', 'sum']);
  for (let i = 0; i < xs.length; i++) {
    table.set(i, 0, xs[i]);
    table.set(i, 1, ys[i]);
  }
  const total = shoelace(plane, t, table, xs, ys);
  // Half the sum is the area, and its sign says which way round the corners go.
  t.set('area', Math.abs(total) / 2);
  t.set('orientation', total > 0 ? 'counter-clockwise' : total < 0 ? 'clockwise' : 'none: no area');
}
