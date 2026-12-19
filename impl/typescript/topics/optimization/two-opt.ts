// 2-opt: improve a travelling-salesman tour by exchanging two of its edges, until no exchange helps.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// An exchange must save more than rounding error. Without this margin two tours of equal length
// could be exchanged for one another for ever.
const MARGIN = 1e-9;

/** City names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/**
 * The square root by Newton's iteration.
 *
 * A tour's length is a sum of distances, so unlike most of geometry this needs real square roots.
 * Newton's iteration is written out, with a fixed number of steps, so that all four languages of
 * this site compute exactly the same lengths. In your own code, call the library's sqrt.
 */
function squareRoot(value: number): number {
  if (value <= 0.0) {
    return 0.0;
  }
  let root = (value + 1.0) / 2.0; // never below the true root
  for (let i = 0; i < 40; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

/** The straight-line distance between every two of the cities 0..cities-1, worked out once. */
function distances(plane: TracedPlane, cities: number): number[][] {
  const table: number[][] = [];
  for (let a = 0; a < cities; a++) {
    const row: number[] = [];
    for (let b = 0; b < cities; b++) {
      const dx = plane.x(b) - plane.x(a);
      const dy = plane.y(b) - plane.y(a);
      row.push(squareRoot(dx * dx + dy * dy));
    }
    table.push(row);
  }
  return table;
}

/** The length of the closed tour: every leg, and the leg from the last city back to the first. */
function tourLength(tour: number[], distance: number[][]): number {
  let total = 0.0;
  for (let i = 0; i < tour.length; i++) {
    total += distance[tour[i]][tour[(i + 1) % tour.length]];
  }
  return total;
}

/** The two ends of the leg from a to b, for drawing it. */
function edge(plane: TracedPlane, a: number, b: number): [number, number][] {
  return [[plane.x(a), plane.y(a)], [plane.x(b), plane.y(b)]];
}

/** Where the cities of the tour are, in the order they are visited. */
function route(plane: TracedPlane, tour: number[]): [number, number][] {
  return tour.map((city) => [plane.x(city), plane.y(city)]);
}

/** Add the tour's length after this many exchanges to the chart. */
function record(chart: TracedPlot, t: Tracer, exchanges: number, length: number): void {
  chart.add('length', exchanges, length);
  t.set('tour length', length);
}

/** Shorten the tour in place until no exchange of two edges shortens it further. */
export function twoOpt(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, tour: number[], distance: number[][],
): number[] {
  const n = tour.length;
  let exchanges = 0;
  record(chart, t, exchanges, tourLength(tour, distance));
  let sweep = 0;
  let improved = true;
  while (improved) {
    improved = false;
    sweep += 1;
    t.set('sweep', sweep);
    for (let i = 0; i < n - 2; i++) {
      plane.path('first edge', edge(plane, tour[i], tour[i + 1]), false, 'active');
      for (let j = i + 2; j < n; j++) {
        if (i === 0 && j === n - 1) {
          continue; // these two edges meet at the first city: there is nothing to exchange
        }
        const a = tour[i];
        const b = tour[i + 1];
        const c = tour[j];
        const d = tour[(j + 1) % n];
        plane.path('second edge', edge(plane, c, d), false, 'active');
        // Replace the edges a-b and c-d by a-c and b-d: is that shorter?
        const saving = distance[a][b] + distance[c][d] - (distance[a][c] + distance[b][d]);
        if (saving > MARGIN) {
          // The exchange reverses the part of the tour from b to c.
          tour.splice(i + 1, j - i, ...tour.slice(i + 1, j + 1).reverse());
          improved = true;
          exchanges += 1;
          plane.path('tour', route(plane, tour), true);
          plane.path('first edge', edge(plane, a, c), false, 'active');
          plane.path('second edge', edge(plane, b, d), false, 'active');
          record(chart, t, exchanges, tourLength(tour, distance));
        }
      }
    }
  }
  t.note('A whole sweep found no exchange that shortens the tour: it is 2-optimal');
  plane.path('first edge', []);
  plane.path('second edge', []);
  plane.path('tour', route(plane, tour), true, 'done');
  return tour;
}

interface Input {
  plane: PlaneSpec;
  cities: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  const tour = input.cities.map(([x, y], i) => plane.add(x, y, name(i))); // in the order given
  plane.path('tour', route(plane, tour), true);
  const chart = t.plot('tour length', ['length'], 'exchanges', 'length');
  twoOpt(plane, chart, t, tour, distances(plane, tour.length));
}
