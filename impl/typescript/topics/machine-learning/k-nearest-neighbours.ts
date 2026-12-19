// k-nearest neighbours: classify a new point by a vote among the k labelled points closest to it.
import { fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

/** The squared straight-line distance between two points of the plane. */
function squaredDistance(plane: TracedPlane, a: number, b: number): number {
  const dx = plane.x(a) - plane.x(b);
  const dy = plane.y(a) - plane.y(b);
  return dx * dx + dy * dy;
}

/** The indices of the k points nearest the query, nearest first. Of two equally near, the earlier comes first. */
function kNearest(plane: TracedPlane, query: number, points: number[], k: number): number[] {
  const nearest: number[] = [];
  const distances: number[] = [];
  for (let i = 0; i < points.length; i++) {
    plane.pair(query, points[i]);
    const distance = squaredDistance(plane, query, points[i]);
    // Find where this point belongs among the nearest found so far.
    let place = nearest.length;
    while (place > 0 && distance < distances[place - 1]) {
      place -= 1;
    }
    if (place < k) {
      nearest.splice(place, 0, i);
      distances.splice(place, 0, distance);
      plane.mark(points[i], 'frontier');
      if (nearest.length > k) {
        plane.mark(points[nearest[k]], 'idle');
        nearest.pop();
        distances.pop();
      }
    }
  }
  return nearest;
}

/** Positions around a circle, close enough together to draw it. */
function circle(cx: number, cy: number, radius: number): [number, number][] {
  const sides = 48;
  const around: [number, number][] = [];
  for (let s = 0; s < sides; s++) {
    const angle = (2.0 * fmath.PI * s) / sides;
    around.push([cx + radius * fmath.cos(angle), cy + radius * fmath.sin(angle)]);
  }
  return around;
}

/** Return the class most common among the k nearest points. A tie goes to the tied class with the nearest point. */
function classify(plane: TracedPlane, t: Tracer, query: number, points: number[], labels: number[], k: number): number {
  const neighbours = kNearest(plane, query, points, k);
  const farthest = points[neighbours[neighbours.length - 1]];
  const reach = Math.sqrt(squaredDistance(plane, query, farthest));
  plane.path('reach', circle(plane.x(query), plane.y(query), reach), true);
  plane.markAll(
    neighbours.map((i) => points[i]),
    'idle',
  );

  const votes = new Array<number>(Math.max(...labels) + 1).fill(0);
  for (const i of neighbours) {
    plane.probe(points[i]);
    votes[labels[i]] += 1;
    t.set(`votes for group ${labels[i] + 1}`, votes[labels[i]]);
  }

  let winner = labels[neighbours[0]];
  for (const i of neighbours) {
    // nearest first, so on equal votes the nearer class is kept
    if (votes[labels[i]] > votes[winner]) {
      winner = labels[i];
    }
  }
  plane.group(query, winner);
  return winner;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number, number][];
  query: [number, number];
  k: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const points: number[] = [];
  const labels: number[] = [];
  for (const [x, y, label] of input.points) {
    const point = plane.add(x, y);
    plane.group(point, label);
    points.push(point);
    labels.push(label);
  }
  const query = plane.add(input.query[0], input.query[1], 'query', 'diamond');
  t.set('k', input.k);
  classify(plane, t, query, points, labels, input.k);
}
