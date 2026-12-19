// Principal component analysis: find the direction along which the data varies most, and measure every point along it.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

/** Move the data so that its mean sits at the origin: PCA is about spread, not position. */
function centre(plane: TracedPlane, points: number[]): void {
  let sumX = 0.0;
  let sumY = 0.0;
  for (const p of points) {
    sumX += plane.x(p);
    sumY += plane.y(p);
  }
  const meanX = sumX / points.length;
  const meanY = sumY / points.length;
  const mean = plane.add(meanX, meanY, 'mean', 'diamond');
  for (const p of points) {
    plane.move(p, plane.x(p) - meanX, plane.y(p) - meanY);
  }
  plane.move(mean, 0.0, 0.0);
}

/** The covariance matrix [[xx, xy], [xy, yy]] of centred data, as its three different entries. */
function covariance(plane: TracedPlane, points: number[]): [number, number, number] {
  let xx = 0.0;
  let xy = 0.0;
  let yy = 0.0;
  for (const p of points) {
    xx += plane.x(p) * plane.x(p);
    xy += plane.x(p) * plane.y(p);
    yy += plane.y(p) * plane.y(p);
  }
  const divisor = Math.max(points.length - 1, 1);
  return [xx / divisor, xy / divisor, yy / divisor];
}

/** The variance of the data measured along the unit vector v: v · (C v). */
function varianceAlong(xx: number, xy: number, yy: number, vx: number, vy: number): number {
  return vx * (xx * vx + xy * vy) + vy * (xy * vx + yy * vy);
}

/** Two ends of the line through the origin along (vx, vy), far enough apart to cross the whole plane. */
function lineThroughOrigin(plane: TracedPlane, vx: number, vy: number): [number, number][] {
  const reach = plane.xMax() - plane.xMin() + (plane.yMax() - plane.yMin());
  return [
    [-reach * vx, -reach * vy],
    [reach * vx, reach * vy],
  ];
}

/**
 * Power iteration: multiply a vector by the matrix and rescale it to length 1, until it stops turning.
 *
 * Each multiplication stretches the vector most along the direction of greatest variance, so
 * that direction takes over. Returns the unit vector it settles on.
 */
function firstComponent(
  plane: TracedPlane,
  t: Tracer,
  xx: number,
  xy: number,
  yy: number,
  startX: number,
  startY: number,
  maxIterations: number,
  tolerance: number,
): [number, number] {
  let length = Math.sqrt(startX * startX + startY * startY);
  let vx = startX / length;
  let vy = startY / length;
  plane.path('direction', lineThroughOrigin(plane, vx, vy));
  t.set('variance along it', varianceAlong(xx, xy, yy, vx, vy));
  for (let iteration = 1; iteration <= maxIterations; iteration++) {
    let wx = xx * vx + xy * vy;
    let wy = xy * vx + yy * vy;
    length = Math.sqrt(wx * wx + wy * wy);
    if (length === 0.0) {
      break; // no variance in this direction at all: nothing to follow
    }
    wx /= length;
    wy /= length;
    const turned = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
    vx = wx;
    vy = wy;
    t.set('iteration', iteration);
    plane.path('direction', lineThroughOrigin(plane, vx, vy));
    t.set('variance along it', varianceAlong(xx, xy, yy, vx, vy));
    if (turned < tolerance * tolerance) {
      break;
    }
  }
  return [vx, vy];
}

/** Replace each point by the nearest point of the line: one coordinate along v instead of two. */
function project(plane: TracedPlane, points: number[], vx: number, vy: number): number[] {
  const scores: number[] = [];
  for (const p of points) {
    const along = plane.x(p) * vx + plane.y(p) * vy;
    plane.move(p, along * vx, along * vy);
    scores.push(along);
  }
  return scores;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  start: [number, number];
  max_iterations: number;
  tolerance: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const points = input.points.map(([x, y]) => plane.add(x, y));
  centre(plane, points);
  const [xx, xy, yy] = covariance(plane, points);
  t.set('variance of x', xx);
  t.set('variance of y', yy);
  t.set('covariance', xy);
  const [vx, vy] = firstComponent(plane, t, xx, xy, yy, input.start[0], input.start[1], input.max_iterations, input.tolerance);
  project(plane, points, vx, vy);
  if (xx + yy > 0.0) {
    t.set('share of variance kept', varianceAlong(xx, xy, yy, vx, vy) / (xx + yy));
  }
}
