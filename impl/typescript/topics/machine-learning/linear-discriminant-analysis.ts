// Linear discriminant analysis: the direction that best separates two classes, and a threshold on it.
//
// Fisher's idea: project the points onto a line so that the two class means land far apart while each class
// stays tightly packed. That direction is w = S_w^-1 (mean B - mean A), where S_w, the within-class scatter,
// adds up how each class spreads around its own mean. A point is put in class B when its projection lies past
// the midpoint of the two projected means. Principal component analysis, which ignores the classes, is drawn
// for comparison: it follows the spread of all the points, which need not separate them at all.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const NAMES = ['A', 'B'];

type Vector = [number, number];

/** The mean of the points of class k. */
function classMean(plane: TracedPlane, points: number[], labels: number[], k: number): Vector {
  let sumX = 0.0;
  let sumY = 0.0;
  let count = 0;
  for (let i = 0; i < points.length; i++) {
    if (labels[i] === k) {
      sumX += plane.x(points[i]);
      sumY += plane.y(points[i]);
      count += 1;
    }
  }
  return [sumX / count, sumY / count];
}

/** S_w: for every point, the outer product of its offset from its own class mean, summed.
 *
 * It is symmetric, [[xx, xy], [xy, yy]], so three numbers describe it. */
function withinScatter(
  plane: TracedPlane,
  scatter: TracedGrid,
  points: number[],
  labels: number[],
  means: Vector[],
): [number, number, number] {
  let xx = 0.0;
  let xy = 0.0;
  let yy = 0.0;
  for (let i = 0; i < points.length; i++) {
    const [meanX, meanY] = means[labels[i]];
    const dx = plane.x(points[i]) - meanX;
    const dy = plane.y(points[i]) - meanY;
    xx += dx * dx;
    xy += dx * dy;
    yy += dy * dy;
  }
  scatter.setReal(0, 0, xx);
  scatter.setReal(0, 1, xy);
  scatter.setReal(1, 0, xy);
  scatter.setReal(1, 1, yy);
  return [xx, xy, yy];
}

/** w = S_w^-1 d for the difference d of the means, scaled to length 1.
 *
 * The inverse of [[a, b], [b, c]] is [[c, -b], [-b, a]] / (a c - b^2). If S_w cannot be inverted (every
 * class lies on a line), the difference of the means itself is used. */
function fisherDirection(xx: number, xy: number, yy: number, dx: number, dy: number): Vector {
  const det = xx * yy - xy * xy;
  let wx: number;
  let wy: number;
  if (det > 0.0) {
    wx = (yy * dx - xy * dy) / det;
    wy = (xx * dy - xy * dx) / det;
  } else {
    wx = dx;
    wy = dy;
  }
  const length = Math.sqrt(wx * wx + wy * wy);
  if (length === 0.0) {
    return [1.0, 0.0];
  }
  return [wx / length, wy / length];
}

/** The direction of greatest spread of all the points together, ignoring the classes.
 *
 * For the covariance [[a, b], [b, c]] the largest eigenvalue is m + sqrt(((a - c) / 2)^2 + b^2) with
 * m = (a + c) / 2, and (b, lambda - a) or (lambda - c, b) points along it. */
function principalDirection(plane: TracedPlane, points: number[]): Vector {
  let sumX = 0.0;
  let sumY = 0.0;
  for (const p of points) {
    sumX += plane.x(p);
    sumY += plane.y(p);
  }
  const meanX = sumX / points.length;
  const meanY = sumY / points.length;
  let a = 0.0;
  let b = 0.0;
  let c = 0.0;
  for (const p of points) {
    const dx = plane.x(p) - meanX;
    const dy = plane.y(p) - meanY;
    a += dx * dx;
    b += dx * dy;
    c += dy * dy;
  }
  const half = (a - c) / 2.0;
  const largest = (a + c) / 2.0 + Math.sqrt(half * half + b * b);
  let vx: number;
  let vy: number;
  if (a >= c) {
    vx = largest - c;
    vy = b;
  } else {
    vx = b;
    vy = largest - a;
  }
  const length = Math.sqrt(vx * vx + vy * vy);
  if (length === 0.0) {
    return [1.0, 0.0];
  }
  return [vx / length, vy / length];
}

/** Two ends of the line through (cx, cy) along (vx, vy), far enough apart to cross the whole plane. */
function lineAlong(plane: TracedPlane, cx: number, cy: number, vx: number, vy: number): Vector[] {
  const reach = plane.xMax() - plane.xMin() + (plane.yMax() - plane.yMin());
  return [
    [cx - reach * vx, cy - reach * vy],
    [cx + reach * vx, cy + reach * vy],
  ];
}

/** Put each point in class B when its projection lies past the midpoint of the projected means.
 *
 * Returns the points that land in the wrong class. */
function misclassified(plane: TracedPlane, points: number[], labels: number[], means: Vector[], vx: number, vy: number): number[] {
  const threshold = ((means[0][0] + means[1][0]) / 2.0) * vx + ((means[0][1] + means[1][1]) / 2.0) * vy;
  const bHigh = (means[1][0] - means[0][0]) * vx + (means[1][1] - means[0][1]) * vy >= 0.0; // which side is B?
  const wrong: number[] = [];
  for (let i = 0; i < points.length; i++) {
    const along = plane.x(points[i]) * vx + plane.y(points[i]) * vy;
    const guess = along > threshold === bHigh ? 1 : 0;
    if (guess !== labels[i]) {
      wrong.push(points[i]);
    }
  }
  return wrong;
}

/** Move every point to the nearest point of the line through (cx, cy) along v: one number instead of two. */
function project(plane: TracedPlane, points: number[], cx: number, cy: number, vx: number, vy: number): void {
  for (const p of points) {
    const along = (plane.x(p) - cx) * vx + (plane.y(p) - cy) * vy;
    plane.move(p, cx + along * vx, cy + along * vy);
  }
}

/** Find the discriminant direction and its decision boundary, compare it with PCA's, and project onto it. */
function lda(plane: TracedPlane, scatter: TracedGrid, t: Tracer, points: number[], labels: number[]): Vector {
  const means = [classMean(plane, points, labels, 0), classMean(plane, points, labels, 1)];
  for (let k = 0; k < 2; k++) {
    const centre = plane.add(means[k][0], means[k][1], `mean ${NAMES[k]}`, 'diamond');
    plane.group(centre, k);
  }
  const [xx, xy, yy] = withinScatter(plane, scatter, points, labels, means);

  const [wx, wy] = fisherDirection(xx, xy, yy, means[1][0] - means[0][0], means[1][1] - means[0][1]);
  const midX = (means[0][0] + means[1][0]) / 2.0;
  const midY = (means[0][1] + means[1][1]) / 2.0;
  plane.path('LDA direction', lineAlong(plane, midX, midY, wx, wy), false, 'path');
  t.set('threshold', midX * wx + midY * wy);
  // The boundary is the line through the midpoint at right angles to w: one side is A, the other B.
  plane.path('boundary', lineAlong(plane, midX, midY, -wy, wx), false, 'done');
  const wrong = misclassified(plane, points, labels, means, wx, wy);
  if (wrong.length > 0) {
    plane.markAll(wrong, 'rejected');
  }
  t.set('errors along LDA', wrong.length);

  const [px, py] = principalDirection(plane, points);
  plane.path('PCA direction', lineAlong(plane, midX, midY, px, py), false, 'visited');
  t.set('errors along PCA', misclassified(plane, points, labels, means, px, py).length);

  project(plane, points, midX, midY, wx, wy);
  return [wx, wy];
}

interface Input {
  plane: PlaneSpec;
  classes: [number, number][][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'LDA direction');
  t.legend('done', 'Boundary');
  t.legend('visited', 'PCA direction');
  t.legend('rejected', 'Misclassified');
  const plane = t.plane('data', input.plane);
  const points: number[] = [];
  const labels: number[] = [];
  for (let k = 0; k < 2; k++) {
    for (const [x, y] of input.classes[k]) {
      const p = plane.add(x, y);
      plane.group(p, k);
      points.push(p);
      labels.push(k);
    }
  }
  const scatter = t.table('within-class scatter', ['x', 'y'], ['x', 'y']);
  lda(plane, scatter, t, points, labels);
}
