// The skyline problem by divide and conquer: outline each half of the buildings, then merge the two outlines.
//
// A skyline is a list of key points (x, height): from x on, until the next key point, the outline
// is at that height. It always ends at height 0.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

type KeyPoint = [number, number];

/** Draw a skyline as a staircase: up or down at each key point, then flat to the next one. */
function draw(plane: TracedPlane, name: string, keyPoints: KeyPoint[], state: string): void {
  const steps: [number, number][] = [];
  let height = 0;
  for (const [x, h] of keyPoints) {
    steps.push([x, height]);
    steps.push([x, h]);
    height = h;
  }
  plane.path(name, steps, false, state);
}

/** Computes the outline of a row of rectangular buildings and draws each merge on the plane. */
class Skyline {
  private readonly plane: TracedPlane;
  private readonly t: Tracer;
  private readonly buildings: number[][];

  constructor(plane: TracedPlane, t: Tracer, buildings: number[][]) {
    this.plane = plane;
    this.t = t;
    this.buildings = buildings;
  }

  /** The skyline of buildings lo..hi. */
  outline(lo: number, hi: number): KeyPoint[] {
    this.t.enter('skyline', { lo, hi });
    let result: KeyPoint[];
    if (lo === hi) {
      const [left, right, height] = this.buildings[lo];
      result = [[left, height], [right, 0]]; // one building: up at its left wall, down at its right
    } else {
      const mid = Math.floor((lo + hi) / 2);
      const first = this.outline(lo, mid);
      const second = this.outline(mid + 1, hi);
      result = this.merge(first, second);
    }
    this.t.exit();
    return result;
  }

  /** Sweep both skylines from left to right. At each key point the outline is the taller of the two. */
  merge(first: KeyPoint[], second: KeyPoint[]): KeyPoint[] {
    const plane = this.plane;
    draw(plane, 'left skyline', first, 'frontier');
    draw(plane, 'right skyline', second, 'pivot');
    plane.path('merged', []);
    const merged: KeyPoint[] = [];
    let firstHeight = 0; // the height of each skyline just right of the sweep line
    let secondHeight = 0;
    let i = 0;
    let j = 0;
    while (i < first.length || j < second.length) {
      // The next key point of either skyline; at a shared x, both move on together.
      let x: number;
      if (j === second.length || (i < first.length && first[i][0] < second[j][0])) {
        x = first[i][0];
        firstHeight = first[i][1];
        i += 1;
      } else if (i === first.length || second[j][0] < first[i][0]) {
        x = second[j][0];
        secondHeight = second[j][1];
        j += 1;
      } else {
        x = first[i][0];
        firstHeight = first[i][1];
        secondHeight = second[j][1];
        i += 1;
        j += 1;
      }
      plane.path('sweep', [[x, plane.yMin()], [x, plane.yMax()]], false, 'active');
      const height = Math.max(firstHeight, secondHeight);
      this.t.set('left height', firstHeight);
      this.t.set('right height', secondHeight);
      if (merged.length === 0 || merged[merged.length - 1][1] !== height) {
        // The outline changes height here: a new key point.
        const before = merged.length > 0 ? merged[merged.length - 1][1] : 0;
        merged.push([x, height]);
        plane.extend('merged', x, before);
        plane.extend('merged', x, height);
      }
    }
    plane.path('sweep', []);
    return merged;
  }
}

/** Return the key points of the outline of the buildings, each given as [left, right, height]. */
export function skyline(plane: TracedPlane, t: Tracer, buildings: number[][]): KeyPoint[] {
  for (const [k, [left, right, height]] of buildings.entries()) {
    const outline: [number, number][] = [[left, 0], [right, 0], [right, height], [left, height]];
    plane.path(`building ${k}`, outline, true, 'rejected');
  }
  if (buildings.length === 0) {
    return [];
  }
  const result = new Skyline(plane, t, buildings).outline(0, buildings.length - 1);
  plane.path('left skyline', []);
  plane.path('right skyline', []);
  plane.path('merged', []);
  draw(plane, 'skyline', result, 'path');
  t.set('key points', result.length);
  return result;
}

export function run(input: { plane: PlaneSpec; buildings: number[][] }, t: Tracer): void {
  const plane = t.plane('city', input.plane);
  skyline(plane, t, input.buildings);
}
