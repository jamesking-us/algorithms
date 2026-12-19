// Do two line segments intersect? Four orientation tests, and a special case for points on one line.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

/** The name of each turn, by its sign. */
function word(sign: number): string {
  return sign === 1 ? 'left turn' : sign === -1 ? 'right turn' : 'collinear';
}

/**
 * Which way the walk a -> b -> c turns: 1 left (counter-clockwise), -1 right, 0 not at all.
 *
 * It is the sign of a cross product: twice the signed area of the triangle a, b, c.
 */
function orientation(plane: TracedPlane, t: Tracer, triple: string, a: number, b: number, c: number): number {
  plane.pair(b, c);
  const abx = plane.x(b) - plane.x(a);
  const aby = plane.y(b) - plane.y(a);
  const acx = plane.x(c) - plane.x(a);
  const acy = plane.y(c) - plane.y(a);
  const turn = abx * acy - aby * acx;
  const sign = turn > 0 ? 1 : turn < 0 ? -1 : 0;
  t.set(triple, word(sign));
  return sign;
}

/** Given that c is on the line through a and b: is it on the segment, between a and b? */
function onSegment(plane: TracedPlane, a: number, b: number, c: number): boolean {
  const withinX = Math.min(plane.x(a), plane.x(b)) <= plane.x(c) && plane.x(c) <= Math.max(plane.x(a), plane.x(b));
  const withinY = Math.min(plane.y(a), plane.y(b)) <= plane.y(c) && plane.y(c) <= Math.max(plane.y(a), plane.y(b));
  return withinX && withinY;
}

/** Do the segments pq and rs have at least one point in common? */
function segmentsIntersect(plane: TracedPlane, t: Tracer, p: number, q: number, r: number, s: number): boolean {
  const pqr = orientation(plane, t, 'PQR', p, q, r);
  const pqs = orientation(plane, t, 'PQS', p, q, s);
  const rsp = orientation(plane, t, 'RSP', r, s, p);
  const rsq = orientation(plane, t, 'RSQ', r, s, q);

  // The general case: each segment has its two ends strictly on opposite sides of the other's line.
  if (pqr * pqs < 0 && rsp * rsq < 0) {
    t.note('R and S are on opposite sides of PQ, and P and Q on opposite sides of RS: the segments cross');
    return true;
  }
  // The special cases: an end on the other segment's line counts only if it is on the segment itself.
  if (pqr === 0 && onSegment(plane, p, q, r)) {
    t.note('R is on the line PQ and between P and Q: the segments intersect');
    return true;
  }
  if (pqs === 0 && onSegment(plane, p, q, s)) {
    t.note('S is on the line PQ and between P and Q: the segments intersect');
    return true;
  }
  if (rsp === 0 && onSegment(plane, r, s, p)) {
    t.note('P is on the line RS and between R and S: the segments intersect');
    return true;
  }
  if (rsq === 0 && onSegment(plane, r, s, q)) {
    t.note('Q is on the line RS and between R and S: the segments intersect');
    return true;
  }
  t.note('Neither segment crosses the other or has an end on it: the segments do not intersect');
  return false;
}

interface Pair {
  case: string;
  points: [number, number][];
}

interface Input {
  plane: PlaneSpec;
  pairs: Pair[];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  input.pairs.forEach((pair, index) => {
    const number = index + 1;
    t.set('case', pair.case);
    const [p, q, r, s] = pair.points.map(([x, y], i) => plane.add(x, y, 'PQRS'[i]));
    const first: [number, number][] = [[plane.x(p), plane.y(p)], [plane.x(q), plane.y(q)]];
    const second: [number, number][] = [[plane.x(r), plane.y(r)], [plane.x(s), plane.y(s)]];
    plane.path(`segment PQ of pair ${number}`, first);
    plane.path(`segment RS of pair ${number}`, second);
    const verdict = segmentsIntersect(plane, t, p, q, r, s) ? 'done' : 'rejected';
    plane.path(`segment PQ of pair ${number}`, first, false, verdict);
    plane.path(`segment RS of pair ${number}`, second, false, verdict);
  });
}
