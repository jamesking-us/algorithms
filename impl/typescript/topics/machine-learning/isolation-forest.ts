// Isolation forest: cut the plane at random until every point stands alone; the points that are cut off soonest are the anomalies.
//
// Each tree picks a coordinate at random and a cut at random between the smallest and largest value of that
// coordinate, splits the points in two, and carries on in each half. A point far from the rest is likely to be
// separated by one of the first cuts; a point in a dense cluster needs many. The number of cuts it takes, the
// path length, averaged over several trees and compared with what a random point of a sample this size would
// need, gives the anomaly score 2^-(average / c(n)): near 1 for anomalies, near 1/2 or below for ordinary points.
import { Prng, fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

const EULER = 0.5772156649015329;
const LN2 = 0.6931471805599453;

/** c(n): the average path length of an unsuccessful search in a binary search tree of n points. */
function averagePath(n: number): number {
  if (n <= 1) {
    return 0.0;
  }
  const harmonic = fmath.log(n - 1.0) + EULER;
  return 2.0 * harmonic - (2.0 * (n - 1.0)) / n;
}

class Forest {
  private readonly plane: TracedPlane;
  private readonly lengths: TracedGrid;
  private readonly points: number[];
  private readonly prng: Prng;
  private readonly maxDepth: number;
  private cuts = 0; // cuts drawn in the current tree

  constructor(plane: TracedPlane, lengths: TracedGrid, points: number[], prng: Prng, maxDepth: number) {
    this.plane = plane;
    this.lengths = lengths;
    this.points = points;
    this.prng = prng;
    this.maxDepth = maxDepth;
  }

  /** Isolate the points `members` (indices into the data) inside box = [x_lo, x_hi, y_lo, y_hi]. */
  grow(tree: number, members: number[], box: number[], depth: number): void {
    if (members.length === 1 || depth === this.maxDepth) {
      this.leaf(tree, members, depth);
      return;
    }
    const lo = [0.0, 0.0];
    const hi = [0.0, 0.0];
    for (let axis = 0; axis < 2; axis++) {
      lo[axis] = this.coordinate(members[0], axis);
      hi[axis] = lo[axis];
      for (const i of members) {
        const value = this.coordinate(i, axis);
        lo[axis] = Math.min(lo[axis], value);
        hi[axis] = Math.max(hi[axis], value);
      }
    }
    if (lo[0] === hi[0] && lo[1] === hi[1]) {
      this.leaf(tree, members, depth); // identical points: no cut can separate them
      return;
    }
    let axis = this.prng.nextInt(2);
    if (lo[axis] === hi[axis]) {
      axis = 1 - axis; // every point has the same value here: cut the other way
    }
    const cut = lo[axis] + this.prng.nextDouble() * (hi[axis] - lo[axis]);
    this.draw(axis, cut, box);
    const left: number[] = [];
    const right: number[] = [];
    for (const i of members) {
      if (this.coordinate(i, axis) < cut) {
        left.push(i);
      } else {
        right.push(i);
      }
    }
    const leftBox = [...box];
    const rightBox = [...box];
    leftBox[2 * axis + 1] = cut;
    rightBox[2 * axis] = cut;
    if (left.length > 0) {
      this.grow(tree, left, leftBox, depth + 1);
    }
    if (right.length > 0) {
      this.grow(tree, right, rightBox, depth + 1);
    }
  }

  coordinate(i: number, axis: number): number {
    return axis === 0 ? this.plane.x(this.points[i]) : this.plane.y(this.points[i]);
  }

  /** Show the cut as a segment across the box it splits. */
  draw(axis: number, cut: number, box: number[]): void {
    this.cuts += 1;
    let ends: [number, number][];
    if (axis === 0) {
      ends = [
        [cut, box[2]],
        [cut, box[3]],
      ];
    } else {
      ends = [
        [box[0], cut],
        [box[1], cut],
      ];
    }
    this.plane.path(`cut ${this.cuts}`, ends);
  }

  /** The points that reached this leaf: their path length is the depth, plus c(size) if several remain. */
  leaf(tree: number, members: number[], depth: number): void {
    const length = depth + averagePath(members.length);
    for (const i of members) {
      this.plane.probe(this.points[i]);
      this.lengths.setReal(i, tree, length);
    }
  }

  /** Remove the cuts of the tree just finished. */
  clear(): void {
    for (let k = 1; k <= this.cuts; k++) {
      this.plane.path(`cut ${k}`, []);
    }
    this.cuts = 0;
  }
}

/** Grow the trees, then score every point from its average path length. Returns the scores. */
function isolationForest(
  plane: TracedPlane,
  lengths: TracedGrid,
  t: Tracer,
  points: number[],
  trees: number,
  seed: number,
  maxDepth: number,
  threshold: number,
): number[] {
  const forest = new Forest(plane, lengths, points, new Prng(seed), maxDepth);
  const n = points.length;
  const whole = [plane.xMin(), plane.xMax(), plane.yMin(), plane.yMax()];
  for (let tree = 0; tree < trees; tree++) {
    t.set('tree', tree + 1);
    if (tree > 0) {
      forest.clear();
    }
    const everyone: number[] = [];
    for (let i = 0; i < n; i++) {
      everyone.push(i);
    }
    forest.grow(tree, everyone, whole, 0);
  }
  const norm = averagePath(n);
  t.set('c(n)', norm);
  const scores: number[] = [];
  for (let i = 0; i < n; i++) {
    let total = 0.0;
    for (let tree = 0; tree < trees; tree++) {
      total += lengths.realValue(i, tree);
    }
    const mean = total / trees;
    lengths.setReal(i, trees, mean);
    const score = norm > 0.0 ? fmath.exp((-mean / norm) * LN2) : 0.5;
    lengths.setReal(i, trees + 1, score);
    scores.push(score);
    if (score > threshold) {
      plane.mark(points[i], 'target');
      lengths.mark(i, trees + 1, 'target');
    }
  }
  return scores;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  trees: number;
  seed: number;
  max_depth: number;
  threshold: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Anomaly');
  const plane = t.plane('data', input.plane);
  const names: string[] = [];
  const points: number[] = [];
  for (const [k, [x, y]] of input.points.entries()) {
    names.push(String.fromCharCode(65 + k));
    points.push(plane.add(x, y, names[k]));
  }
  const trees = input.trees;
  const columns: string[] = [];
  for (let k = 0; k < trees; k++) {
    columns.push(`tree ${k + 1}`);
  }
  columns.push('mean', 'score');
  const lengths = t.table('path lengths', names, columns);
  isolationForest(plane, lengths, t, points, trees, input.seed, input.max_depth, input.threshold);
}
