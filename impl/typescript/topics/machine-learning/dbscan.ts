// DBSCAN: grow each cluster outward from points with enough close neighbours; what no cluster reaches is noise.
import { fmath, type PlaneSpec, type TracedPlane, type TracedQueue, type Tracer } from '#algoviz';

const UNVISITED = -2;
const NOISE = -1;

/** Every point within eps of point p, p itself included, in input order. */
function neighbours(plane: TracedPlane, points: number[], p: number, eps: number): number[] {
  const near: number[] = [];
  for (let q = 0; q < points.length; q++) {
    const dx = plane.x(points[q]) - plane.x(points[p]);
    const dy = plane.y(points[q]) - plane.y(points[p]);
    if (dx * dx + dy * dy <= eps * eps) {
      near.push(q);
    }
  }
  return near;
}

/** Positions around a circle, close enough together to draw it. */
function circle(cx: number, cy: number, radius: number): [number, number][] {
  const sides = 40;
  const around: [number, number][] = [];
  for (let s = 0; s < sides; s++) {
    const angle = (2.0 * fmath.PI * s) / sides;
    around.push([cx + radius * fmath.cos(angle), cy + radius * fmath.sin(angle)]);
  }
  return around;
}

/** One run of DBSCAN over the points of a plane. */
class Dbscan {
  readonly plane: TracedPlane;
  readonly queue: TracedQueue<number>;
  readonly t: Tracer;
  readonly points: number[];
  readonly eps: number;
  readonly minPoints: number;
  readonly labels: number[]; // the cluster of each point, or NOISE
  readonly core: boolean[];
  clusters = 0;

  constructor(plane: TracedPlane, queue: TracedQueue<number>, t: Tracer, points: number[], eps: number, minPoints: number) {
    this.plane = plane;
    this.queue = queue;
    this.t = t;
    this.points = points;
    this.eps = eps;
    this.minPoints = minPoints;
    this.labels = new Array<number>(points.length).fill(UNVISITED);
    this.core = new Array<boolean>(points.length).fill(false);
  }

  /** Count the points within eps of p. With at least minPoints, p is a core point: return them. Otherwise null. */
  denseAround(p: number): number[] | null {
    const centre = this.points[p];
    const reach = 'reach of point ' + String(p);
    this.plane.path(reach, circle(this.plane.x(centre), this.plane.y(centre), this.eps), true);
    const near = neighbours(this.plane, this.points, p, this.eps);
    this.t.set('neighbours', near.length);
    if (near.length < this.minPoints) {
      this.plane.path(reach, []);
      return null;
    }
    this.core[p] = true;
    return near;
  }

  /** The neighbours of a core point belong to its cluster. Those not seen before will be examined in turn. */
  claim(near: number[], cluster: number): void {
    for (const q of near) {
      if (this.labels[q] === NOISE) {
        // Seen before and found not to be a core point: it joins as a border point, and the search stops there.
        this.labels[q] = cluster;
        this.plane.mark(this.points[q], 'idle');
        this.plane.group(this.points[q], cluster);
      } else if (this.labels[q] === UNVISITED) {
        this.labels[q] = cluster;
        this.plane.group(this.points[q], cluster);
        this.plane.mark(this.points[q], 'frontier');
        this.queue.push(q);
      }
    }
  }

  /** Label every point with the number of its cluster, or with NOISE. */
  cluster(): number[] {
    for (let p = 0; p < this.points.length; p++) {
      if (this.labels[p] !== UNVISITED) {
        continue;
      }
      let near = this.denseAround(p);
      if (near === null) {
        this.labels[p] = NOISE; // for now: a cluster found later may still reach it
        this.plane.mark(this.points[p], 'rejected');
        continue;
      }
      // A core point that belongs to no cluster yet starts a new one.
      const cluster = this.clusters;
      this.clusters += 1;
      this.t.set('clusters', this.clusters);
      this.labels[p] = cluster;
      this.plane.group(this.points[p], cluster);
      this.claim(near, cluster);
      while (!this.queue.empty()) {
        const q = this.queue.pop();
        this.plane.mark(this.points[q], 'idle');
        near = this.denseAround(q);
        if (near !== null) {
          this.claim(near, cluster); // a core point: the cluster grows through it
        }
      }
    }
    return this.labels;
  }
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  eps: number;
  min_points: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const points = input.points.map(([x, y]) => plane.add(x, y));
  const queue = t.queue('to visit');
  t.set('eps', input.eps);
  t.set('min_points', input.min_points);
  const search = new Dbscan(plane, queue, t, points, input.eps, input.min_points);
  const labels = search.cluster();
  t.set('neighbours', null);
  t.set('core points', search.core.filter((isCore) => isCore).length);
  t.set('border points', labels.filter((label, p) => label !== NOISE && !search.core[p]).length);
  t.set('noise points', labels.filter((label) => label === NOISE).length);
}
