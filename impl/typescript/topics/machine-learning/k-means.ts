// k-means: split points into k groups by moving each group's centroid to the mean of its points.
import { Prng, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** The squared straight-line distance between two points of the plane. */
function squaredDistance(plane: TracedPlane, a: number, b: number): number {
  const dx = plane.x(a) - plane.x(b);
  const dy = plane.y(a) - plane.y(b);
  return dx * dx + dy * dy;
}

/** Initialisation: start each centroid on a different data point, chosen at random. */
function chooseCentroids(plane: TracedPlane, points: number[], k: number, prng: Prng): number[] {
  const order = points.map((_, i) => i);
  prng.shuffle(order);
  const centroids: number[] = [];
  for (let c = 0; c < k; c++) {
    const start = points[order[c]];
    const centroid = plane.add(plane.x(start), plane.y(start), `centre ${c + 1}`, 'diamond');
    plane.group(centroid, c);
    centroids.push(centroid);
  }
  return centroids;
}

/** The index of the centroid closest to the point; the earliest one if several are equally close. */
function nearest(plane: TracedPlane, point: number, centroids: number[]): number {
  let best = 0;
  let bestDistance = 0.0;
  for (let c = 0; c < centroids.length; c++) {
    plane.pair(point, centroids[c]);
    const distance = squaredDistance(plane, point, centroids[c]);
    if (c === 0 || distance < bestDistance) {
      best = c;
      bestDistance = distance;
    }
  }
  return best;
}

/** What k-means reduces: the sum of squared distances from every point to its own centroid. */
function totalError(plane: TracedPlane, points: number[], centroids: number[], assignment: number[]): number {
  let total = 0.0;
  for (let i = 0; i < points.length; i++) {
    total += squaredDistance(plane, points[i], centroids[assignment[i]]);
  }
  return total;
}

/** Move the centroids until no point changes group. Return the group of each point. */
export function kMeans(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  points: number[],
  centroids: number[],
  maxRounds: number,
): number[] {
  const assignment = new Array<number>(points.length).fill(-1);
  for (let round = 1; round <= maxRounds; round++) {
    t.set('round', round);
    // Assignment step: every point joins the group of its nearest centroid.
    let changed = 0;
    for (let i = 0; i < points.length; i++) {
      const group = nearest(plane, points[i], centroids);
      if (group !== assignment[i]) {
        assignment[i] = group;
        plane.group(points[i], group);
        changed++;
      }
    }
    t.set('changed', changed);
    chart.add('error', round, totalError(plane, points, centroids, assignment));
    if (changed === 0) {
      t.note('No point changed group, so no centroid will move: finished');
      break;
    }

    // Update step: every centroid moves to the mean of its group.
    for (let c = 0; c < centroids.length; c++) {
      let sumX = 0.0;
      let sumY = 0.0;
      let count = 0;
      for (let i = 0; i < points.length; i++) {
        if (assignment[i] === c) {
          sumX += plane.x(points[i]);
          sumY += plane.y(points[i]);
          count++;
        }
      }
      if (count === 0) {
        continue; // a centroid that lost all its points stays where it is
      }
      const meanX = sumX / count;
      const meanY = sumY / count;
      if (meanX !== plane.x(centroids[c]) || meanY !== plane.y(centroids[c])) {
        plane.move(centroids[c], meanX, meanY);
      }
    }
  }
  return assignment;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  k: number;
  seed: number;
  max_rounds: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const points = input.points.map(([x, y]) => plane.add(x, y));
  const chart = t.plot('error', ['error'], 'round', 'squared distance');
  const centroids = chooseCentroids(plane, points, input.k, new Prng(input.seed));
  kMeans(plane, chart, t, points, centroids, input.max_rounds);
}
