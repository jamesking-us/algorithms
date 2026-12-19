// Point in polygon by ray casting: shoot a ray to the right and count the edges it crosses.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/**
 * Is the point inside the polygon? `polygon` lists the corners in order; the last joins the first.
 *
 * A point exactly on the boundary may be reported either way.
 */
function inside(plane: TracedPlane, t: Tracer, polygon: [number, number][], point: number): boolean {
  const x = plane.x(point);
  const y = plane.y(point);
  plane.path('ray', [[x, y], [plane.xMax(), y]], false, 'active');
  let crossings = 0;
  const marks: number[] = [];
  t.set('crossings', crossings);
  for (let i = 0; i < polygon.length; i++) {
    const [ax, ay] = polygon[i];
    const [bx, by] = polygon[(i + 1) % polygon.length];
    plane.path('edge', [[ax, ay], [bx, by]], false, 'frontier');
    // The half-open rule: an end exactly level with the point counts as below it. An edge then
    // meets the ray's line only if exactly one of its ends is above, and a level edge never does.
    if ((ay > y) !== (by > y)) {
      // Where the edge is level with the point. It is a crossing if that is to the right.
      const levelX = ax + (y - ay) * (bx - ax) / (by - ay);
      if (levelX > x) {
        crossings++;
        marks.push(plane.add(levelX, y, null, 'diamond'));
        t.set('crossings', crossings);
      }
    }
  }
  // Each crossing passes from inside to outside or back, and far to the right is outside.
  const odd = crossings % 2 === 1;
  plane.mark(point, odd ? 'done' : 'rejected');
  if (marks.length > 0) {
    plane.removeAll(marks);
  }
  return odd;
}

interface Input {
  plane: PlaneSpec;
  polygon: [number, number][];
  queries: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  const polygon = input.polygon.map(([x, y]): [number, number] => [x, y]);
  plane.path('polygon', polygon, true);
  input.queries.forEach(([x, y], i) => {
    inside(plane, t, polygon, plane.add(x, y, name(i)));
  });
  plane.path('edge', []);
  plane.path('ray', []);
}
