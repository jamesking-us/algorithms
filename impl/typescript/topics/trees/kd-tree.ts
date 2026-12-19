// A k-d tree in two dimensions: split at the median on x, then on y, and search by pruning whole cells.
import { fmath, type PlaneSpec, type TracedNode, type TracedNodes, type TracedPlane, type Tracer } from '#algoviz';

const X = 0; // the axis of a node that compares x; 1 compares y
const STEPS = 36; // corners of the polygon drawn for a circle
const TURN = 6.283185307179586 / STEPS;

type Box = [number, number, number, number];
type Line = [number, number][];

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode('A'.charCodeAt(0) + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/** A circle around (cx, cy) through (px, py), as a polygon: no square root is needed. */
function circle(cx: number, cy: number, px: number, py: number): Line {
  const dx = px - cx;
  const dy = py - cy;
  const corners: Line = [];
  for (let k = 0; k < STEPS; k++) {
    const c = fmath.cos(k * TURN);
    const s = fmath.sin(k * TURN);
    corners.push([cx + (dx * c - dy * s), cy + (dx * s + dy * c)]);
  }
  return corners;
}

/**
 * Points in a 2-d tree.
 *
 * A node at even depth splits its cell with a vertical line through its point and compares
 * x; a node at odd depth splits with a horizontal line and compares y. Points on the low
 * side of the line (equal coordinates included) are in the left subtree, points on the
 * high side in the right subtree.
 */
export class KdTree {
  private readonly t: Tracer;
  private readonly plane: TracedPlane;
  private readonly xs: number[];
  private readonly ys: number[];
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly point: number[] = []; // the point each node holds, by node number
  private readonly axis: number[] = []; // the coordinate each node compares
  private readonly line: Line[] = []; // each node's splitting line, for drawing
  private measured = 0;
  private pruned = 0;
  private best = -1;
  private bestD2 = 0;

  constructor(t: Tracer, plane: TracedPlane, xs: number[], ys: number[]) {
    this.t = t;
    this.plane = plane;
    this.xs = xs;
    this.ys = ys;
    this.nodes = t.nodes('tree', 'tree');
  }

  coord(p: number, axis: number): number {
    return axis === X ? this.xs[p] : this.ys[p];
  }

  // -- building ------------------------------------------------------------------

  /** Build the tree over the points. `box` is the plane: x_lo, y_lo, x_hi, y_hi. */
  build(points: number[], box: Box): void {
    this.root = this.buildCell(points, 0, box, null, '');
    this.nodes.pointer('root', this.root);
  }

  /** Make the subtree for the points in one cell and hang it from `parent` on `side`. */
  private buildCell(points: number[], depth: number, box: Box, parent: TracedNode | null, side: string): TracedNode | null {
    if (points.length === 0) {
      return null;
    }
    const axis = depth % 2;
    this.plane.markAll(points, 'frontier');
    // The median in this coordinate; ties are broken by the other coordinate, then by number.
    const ordered = [...points].sort((a, b) =>
      this.coord(a, axis) - this.coord(b, axis) || this.coord(a, 1 - axis) - this.coord(b, 1 - axis) || a - b);
    const middle = Math.floor(ordered.length / 2);
    const p = ordered[middle];
    this.plane.mark(p, 'pivot');
    const [xLo, yLo, xHi, yHi] = box;
    let line: Line;
    let lowBox: Box;
    let highBox: Box;
    if (axis === X) {
      line = [[this.xs[p], yLo], [this.xs[p], yHi]];
      lowBox = [xLo, yLo, this.xs[p], yHi];
      highBox = [this.xs[p], yLo, xHi, yHi];
    } else {
      line = [[xLo, this.ys[p]], [xHi, this.ys[p]]];
      lowBox = [xLo, yLo, xHi, this.ys[p]];
      highBox = [xLo, this.ys[p], xHi, yHi];
    }
    this.plane.path('split ' + name(p), line);

    const node = this.nodes.create(p, name(p));
    node.note(axis === X ? 'x' : 'y');
    this.point.push(p);
    this.axis.push(axis);
    this.line.push(line);
    if (parent !== null) {
      parent.setChild(side, node);
    }
    this.plane.mark(p, 'done');

    this.buildCell(ordered.slice(0, middle), depth + 1, lowBox, node, 'left');
    this.buildCell(ordered.slice(middle + 1), depth + 1, highBox, node, 'right');
    return node;
  }

  // -- nearest neighbour ---------------------------------------------------------

  distance2(p: number, qx: number, qy: number): number {
    const dx = this.xs[p] - qx;
    const dy = this.ys[p] - qy;
    return dx * dx + dy * dy;
  }

  /** The point nearest to (qx, qy), which is point `q` of the plane. Squared distances only. */
  nearest(q: number, qx: number, qy: number): number {
    this.best = -1;
    this.bestD2 = 0;
    this.nearestIn(this.root, q, qx, qy);
    this.nodes.drop('cur');
    return this.best;
  }

  private nearestIn(node: TracedNode | null, q: number, qx: number, qy: number): void {
    if (node === null) {
      return;
    }
    const p = this.point[node.id];
    const axis = this.axis[node.id];
    this.nodes.pointer('cur', node);
    this.plane.pair(q, p);
    const d2 = this.distance2(p, qx, qy);
    this.measured += 1;
    this.t.set('measured', this.measured);
    if (this.best < 0 || d2 < this.bestD2) {
      if (this.best >= 0) {
        this.plane.mark(this.best, 'visited');
      }
      this.best = p;
      this.bestD2 = d2;
      this.plane.mark(p, 'path');
      this.plane.path('best', [[qx, qy], [this.xs[p], this.ys[p]]], false, 'path');
      this.plane.path('reach', circle(qx, qy, this.xs[p], this.ys[p]), true, 'frontier');
      this.t.set('best', name(p));
      this.t.set('best d²', d2);
    } else {
      this.plane.mark(p, 'visited');
    }
    node.mark('visited');

    // Search the side of the line the query is on first: the best is most likely there.
    const gap = (axis === X ? qx : qy) - this.coord(p, axis);
    const near = gap < 0 ? node.left : node.right;
    const far = gap < 0 ? node.right : node.left;
    this.nearestIn(near, q, qx, qy);
    if (far === null) {
      return;
    }
    // The far side can only hold a nearer point if the line is nearer than the best so far.
    this.nodes.pointer('cur', node);
    this.plane.path('split ' + name(p), this.line[node.id], false, 'active');
    if (gap * gap < this.bestD2) {
      this.t.note(`The line through ${name(p)} is ${Math.abs(gap)} away: `
        + `${Math.abs(gap)}² = ${gap * gap} < ${this.bestD2}, the best d², so a nearer point may lie beyond it`);
      this.plane.path('split ' + name(p), this.line[node.id]);
      this.nearestIn(far, q, qx, qy);
    } else {
      this.t.note(`The line through ${name(p)} is ${Math.abs(gap)} away: `
        + `${Math.abs(gap)}² = ${gap * gap} ≥ ${this.bestD2}, the best d², so skip everything beyond it`);
      this.plane.path('split ' + name(p), this.line[node.id]);
      this.prune(far);
    }
  }

  // -- range search --------------------------------------------------------------

  /** Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included. */
  search(box: Box): number[] {
    const found: number[] = [];
    this.searchIn(this.root, box, found);
    this.nodes.drop('cur');
    return found;
  }

  private searchIn(node: TracedNode | null, box: Box, found: number[]): void {
    if (node === null) {
      return;
    }
    const p = this.point[node.id];
    const axis = this.axis[node.id];
    const [xLo, yLo, xHi, yHi] = box;
    this.nodes.pointer('cur', node);
    this.plane.probe(p);
    this.measured += 1;
    this.t.set('measured', this.measured);
    if (xLo <= this.xs[p] && this.xs[p] <= xHi && yLo <= this.ys[p] && this.ys[p] <= yHi) {
      found.push(p);
      this.plane.mark(p, 'path');
      node.mark('path');
      this.t.set('found', found.length);
    } else {
      this.plane.mark(p, 'visited');
      node.mark('visited');
    }
    // The left subtree is on the low side of the line, the right subtree on the high side.
    const c = this.coord(p, axis);
    const lo = axis === X ? xLo : yLo;
    const hi = axis === X ? xHi : yHi;
    if (lo <= c) {
      this.searchIn(node.left, box, found);
    } else {
      this.prune(node.left);
    }
    if (c <= hi) {
      this.searchIn(node.right, box, found);
    } else {
      this.prune(node.right);
    }
  }

  // -- shared --------------------------------------------------------------------

  /** Skip a whole subtree: none of its points is looked at. */
  prune(node: TracedNode | null): void {
    if (node === null) {
      return;
    }
    const skipped: number[] = [];
    this.collect(node, skipped);
    this.nodes.pointer('cur', node);
    node.mark('rejected');
    this.plane.markAll(skipped, 'rejected');
    this.pruned += skipped.length;
    this.t.set('skipped', this.pruned);
  }

  /** The points of a subtree, untraced. */
  collect(node: TracedNode | null, out: number[]): void {
    if (node === null) {
      return;
    }
    out.push(this.point[node.id]);
    this.collect(node.left, out);
    this.collect(node.right, out);
  }
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  nearest?: [number, number];
  range?: Box;
}

export function run(input: Input, t: Tracer): void {
  const spec = input.plane;
  const plane = t.plane('plane', spec);
  const xs = input.points.map((p) => p[0]);
  const ys = input.points.map((p) => p[1]);
  const points: number[] = [];
  for (let i = 0; i < xs.length; i++) {
    points.push(plane.add(xs[i], ys[i], name(i)));
  }
  const tree = new KdTree(t, plane, xs, ys);
  tree.build(points, [spec.x_min, spec.y_min, spec.x_max, spec.y_max]);
  t.set('points', points.length);

  if (input.nearest !== undefined) {
    const [qx, qy] = input.nearest;
    plane.markAll(points, 'idle');
    const q = plane.add(qx, qy, 'q', 'diamond');
    plane.mark(q, 'target');
    tree.nearest(q, qx, qy);
  }
  if (input.range !== undefined) {
    const box: Box = [input.range[0], input.range[1], input.range[2], input.range[3]];
    plane.markAll(points, 'idle');
    plane.path('range', [[box[0], box[1]], [box[2], box[1]], [box[2], box[3]], [box[0], box[3]]], true, 'target');
    tree.search(box);
  }
}
