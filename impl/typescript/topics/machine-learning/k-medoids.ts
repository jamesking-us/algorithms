// k-medoids (PAM): pick k of the points as centres, then keep making the one swap of a centre for a point that lowers the total distance most.
import { Prng, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** Manhattan distance: k-medoids works with any measure of dissimilarity, and this one needs no square root. */
function distance(plane: TracedPlane, a: number, b: number): number {
  return Math.abs(plane.x(a) - plane.x(b)) + Math.abs(plane.y(a) - plane.y(b));
}

/** The index of the medoid closest to the point; the earliest one if several are equally close. */
function nearest(plane: TracedPlane, point: number, medoids: number[]): number {
  let best = 0;
  for (let c = 1; c < medoids.length; c++) {
    if (distance(plane, point, medoids[c]) < distance(plane, point, medoids[best])) {
      best = c;
    }
  }
  return best;
}

/** What PAM reduces: the sum of the distances from every point to its nearest medoid. */
function totalCost(plane: TracedPlane, points: number[], medoids: number[]): number {
  let total = 0.0;
  for (const p of points) {
    total += distance(plane, p, medoids[nearest(plane, p, medoids)]);
  }
  return total;
}

/** Make the best improving swap until none improves. Return the medoids. */
function kMedoids(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  points: number[],
  medoids: number[],
  markers: number[],
  maxSwaps: number,
): number[] {
  const groups = new Array<number>(points.length).fill(-1);
  for (let swap = 0; swap <= maxSwaps; swap++) {
    // Everyone joins the nearest medoid; show the total distance this costs.
    for (let i = 0; i < points.length; i++) {
      const group = nearest(plane, points[i], medoids);
      if (group !== groups[i]) {
        groups[i] = group;
        plane.group(points[i], group);
      }
    }
    const cost = totalCost(plane, points, medoids);
    t.set('cost', cost);
    chart.add('cost', swap, cost);
    if (swap === maxSwaps) {
      break;
    }

    // Try every swap of a medoid for a point that is not one, and remember the cheapest.
    let bestCost = cost;
    let bestC = -1;
    let bestPoint = -1;
    for (let c = 0; c < medoids.length; c++) {
      for (const p of points) {
        if (medoids.includes(p)) {
          continue;
        }
        plane.pair(medoids[c], p);
        const trial = [...medoids];
        trial[c] = p;
        const trialCost = totalCost(plane, points, trial);
        t.set('candidate cost', trialCost);
        if (trialCost < bestCost) {
          bestCost = trialCost;
          bestC = c;
          bestPoint = p;
        }
      }
    }
    t.set('candidate cost', null);
    if (bestC < 0) {
      t.note('No swap lowers the total distance: finished');
      break;
    }
    medoids[bestC] = bestPoint;
    plane.move(markers[bestC], plane.x(bestPoint), plane.y(bestPoint));
  }
  return medoids;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  seed: number;
  k: number;
  max_swaps: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const points = input.points.map(([x, y]) => plane.add(x, y));
  const chart = t.plot('cost', ['cost'], 'swap', 'total distance');

  // Start from k different points chosen at random.
  const order = [...points.keys()];
  new Prng(input.seed).shuffle(order);
  const medoids: number[] = [];
  const markers: number[] = [];
  for (let c = 0; c < input.k; c++) {
    const medoid = points[order[c]];
    medoids.push(medoid);
    const marker = plane.add(plane.x(medoid), plane.y(medoid), 'medoid ' + String(c + 1), 'diamond');
    plane.group(marker, c);
    markers.push(marker);
  }
  kMedoids(plane, chart, t, points, medoids, markers, input.max_swaps);
}
