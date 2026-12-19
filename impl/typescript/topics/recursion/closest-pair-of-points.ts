// Closest pair of points by divide and conquer: split with a line, solve each side, check a strip.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

/**
 * A square root by Newton's iteration, used only to draw the strip at its true width.
 *
 * The search itself never needs one. It is written out, with a fixed number of steps, so that
 * all four languages of this site compute exactly the same number.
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

/** Merge two lists of points that are each in order of y, as merge sort does. */
function mergeByY(plane: TracedPlane, low: number[], high: number[]): number[] {
  const merged: number[] = [];
  let i = 0;
  let j = 0;
  while (i < low.length && j < high.length) {
    if (plane.y(high[j]) < plane.y(low[i])) {
      merged.push(high[j]);
      j += 1;
    } else {
      merged.push(low[i]);
      i += 1;
    }
  }
  return [...merged, ...low.slice(i), ...high.slice(j)];
}

/**
 * Finds the two points of a plane that are nearest to each other.
 *
 * The points are numbered from left to right, so points lo..hi are a vertical slab of the plane.
 * Distances are kept squared: the smaller of two squares belongs to the smaller of two distances,
 * so no square root is needed to compare them.
 */
class ClosestPair {
  private readonly plane: TracedPlane;
  private readonly t: Tracer;
  private best = Infinity; // the smallest squared distance measured so far
  pair: [number, number] = [-1, -1]; // the two points that are that far apart

  constructor(plane: TracedPlane, t: Tracer) {
    this.plane = plane;
    this.t = t;
  }

  /** Measure one pair, and remember it if it is the closest so far. */
  measure(a: number, b: number): void {
    const plane = this.plane;
    plane.pair(a, b);
    const dx = plane.x(b) - plane.x(a);
    const dy = plane.y(b) - plane.y(a);
    const squared = dx * dx + dy * dy;
    if (squared < this.best) {
      this.best = squared;
      this.pair = [a, b];
      plane.path('closest pair', [[plane.x(a), plane.y(a)], [plane.x(b), plane.y(b)]], false, 'path');
      this.t.set('best squared distance', squared);
    }
  }

  /** Show the vertical line that divides the slab being solved. */
  drawLine(x: number): void {
    this.plane.path('dividing line', [[x, this.plane.yMin()], [x, this.plane.yMax()]], false, 'pivot');
  }

  /** Show the strip around the dividing line as a box from the bottom of the plane to the top. */
  drawStrip(west: number, east: number): void {
    const low = this.plane.yMin();
    const high = this.plane.yMax();
    const box: [number, number][] = [[west, low], [east, low], [east, high], [west, high]];
    this.plane.path('strip', box, true, 'frontier');
  }

  /** Find the closest pair among points lo..hi. Return those points in order of y. */
  solve(lo: number, hi: number): number[] {
    const plane = this.plane;
    this.t.enter('closest', { lo, hi });
    if (hi - lo < 3) {
      // Two or three points: measure every pair.
      for (let a = lo; a < hi + 1; a++) {
        for (let b = a + 1; b < hi + 1; b++) {
          this.measure(a, b);
        }
      }
      const byY: number[] = [];
      for (let p = lo; p < hi + 1; p++) {
        byY.push(p);
      }
      byY.sort((p, q) => plane.y(p) - plane.y(q) || p - q);
      this.t.exit();
      return byY;
    }

    // Divide: a vertical line between the two middle points.
    const mid = Math.floor((lo + hi) / 2);
    const line = (plane.x(mid) + plane.x(mid + 1)) / 2.0;
    this.drawLine(line);
    const left = this.solve(lo, mid);
    const right = this.solve(mid + 1, hi);
    const byY = mergeByY(plane, left, right);

    // Combine: a closer pair with one point on each side lies within the best distance of the line.
    this.drawLine(line);
    const reach = squareRoot(this.best);
    this.drawStrip(Math.max(line - reach, plane.x(lo)), Math.min(line + reach, plane.x(hi)));
    const strip = byY.filter((p) => (plane.x(p) - line) * (plane.x(p) - line) < this.best);
    if (strip.length >= 2) {
      plane.markAll(strip, 'active');
      for (let i = 0; i < strip.length; i++) {
        // Going up the strip, stop at the first point too far above: the rest are farther still.
        for (let j = i + 1; j < strip.length; j++) {
          const rise = plane.y(strip[j]) - plane.y(strip[i]);
          if (rise * rise >= this.best) {
            break;
          }
          this.measure(strip[i], strip[j]);
        }
      }
      plane.markAll(strip, 'idle');
    }
    this.t.exit();
    return byY;
  }
}

/** Return the closest two of the points 0..count-1, which must be numbered from left to right. */
export function closestPair(plane: TracedPlane, t: Tracer, count: number): [number, number] {
  const search = new ClosestPair(plane, t);
  if (count >= 2) {
    search.solve(0, count - 1);
    plane.path('dividing line', []);
    plane.path('strip', []);
    plane.mark(search.pair[0], 'path');
    plane.mark(search.pair[1], 'path');
  }
  return search.pair;
}

export function run(input: { plane: PlaneSpec; points: [number, number][] }, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  // Sort by x first (by y where x is equal), so that a range of point numbers is a vertical slab.
  const points = [...input.points].sort((p, q) => p[0] - q[0] || p[1] - q[1]);
  for (const [i, [x, y]] of points.entries()) {
    plane.add(x, y, String(i));
  }
  t.note('Points are numbered left to right. Distances are compared squared, so no square root is needed');
  closestPair(plane, t, input.points.length);
}
