// Barnes-Hut: a quadtree that knows the mass and centre of mass of every square, and a force computation that
// treats a far-away square as one body.
import type { TracedPlane, Tracer } from '#algoviz';

/** Body names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/** A square of the plane, x <= px < x + size and y <= py < y + size, with the total mass of the bodies in it
 * and their mass-weighted coordinate sums (whole numbers, so the tree is exact). A leaf holds at most one body;
 * a square that has split holds none itself, and its four children cover it. */
class Square {
  number: number;
  x: number;
  y: number;
  size: number;
  body = -1;
  mass = 0;
  massX = 0;
  massY = 0;
  children: Square[] = [];

  constructor(number: number, x: number, y: number, size: number) {
    this.number = number;
    this.x = x;
    this.y = y;
    this.size = size;
  }

  corners(): [number, number][] {
    return [
      [this.x, this.y],
      [this.x + this.size, this.y],
      [this.x + this.size, this.y + this.size],
      [this.x, this.y + this.size],
    ];
  }

  holds(px: number, py: number): boolean {
    return this.x <= px && px < this.x + this.size && this.y <= py && py < this.y + this.size;
  }
}

class BarnesHut {
  t: Tracer;
  plane: TracedPlane;
  xs: number[];
  ys: number[];
  masses: number[];
  squares: Square[] = [];
  root: Square;
  target = 0;
  theta = 0.0;
  arrow = 0.0;
  ax = 0.0;
  ay = 0.0;
  interactions = 0;

  constructor(t: Tracer, plane: TracedPlane, xs: number[], ys: number[], masses: number[], size: number) {
    this.t = t;
    this.plane = plane;
    this.xs = xs;
    this.ys = ys;
    this.masses = masses;
    this.root = this.newSquare(0, 0, size);
  }

  newSquare(x: number, y: number, size: number): Square {
    const square = new Square(this.squares.length, x, y, size);
    this.squares.push(square);
    this.draw('square', square, 'rejected');
    return square;
  }

  /** Outline a square. The walk outlines the squares it opens or groups afresh, on top of the tree. */
  draw(kind: string, square: Square, state: string): void {
    this.plane.path(`${kind} ${square.number}`, square.corners(), true, state);
  }

  /** Which child holds the body: 0 south-west, 1 south-east, 2 north-west, 3 north-east. */
  quadrant(square: Square, b: number): number {
    const half = Math.floor(square.size / 2);
    const east = this.xs[b] >= square.x + half ? 1 : 0;
    const north = this.ys[b] >= square.y + half ? 2 : 0;
    return east + north;
  }

  addMass(square: Square, b: number): void {
    square.mass += this.masses[b];
    square.massX += this.masses[b] * this.xs[b];
    square.massY += this.masses[b] * this.ys[b];
  }

  // -- building ------------------------------------------------------------------

  /** Walk down from the root, adding the body's mass to every square on the way, to an empty leaf. A leaf
   * that already holds a body splits, and both carry on down until they are apart. */
  insert(b: number): void {
    let square = this.root;
    while (true) {
      this.addMass(square, b);
      if (square.children.length > 0) {
        square = square.children[this.quadrant(square, b)];
      } else if (square.body === -1) {
        square.body = b;
        return;
      } else {
        this.split(square);
        square = square.children[this.quadrant(square, b)];
      }
    }
  }

  split(square: Square): void {
    const half = Math.floor(square.size / 2);
    for (let k = 0; k < 4; k++) {
      square.children.push(this.newSquare(square.x + half * (k % 2), square.y + half * Math.floor(k / 2), half));
    }
    const old = square.body;
    square.body = -1;
    const child = square.children[this.quadrant(square, old)];
    child.body = old;
    this.addMass(child, old);
    this.t.set('squares', this.squares.length);
  }

  // -- the force on one body -----------------------------------------------------

  /** The pull on the target: m * (dx, dy) / r^2 from every body, the two-dimensional law of gravity, with a
   * far-away square standing in for all its bodies at their centre of mass. */
  force(target: number, theta: number, arrow: number): [number, number] {
    this.target = target;
    this.theta = theta;
    this.arrow = arrow;
    this.ax = 0.0;
    this.ay = 0.0;
    this.interactions = 0;
    this.visit(this.root);
    return [this.ax, this.ay];
  }

  visit(square: Square): void {
    if (square.mass === 0 || square.body === this.target) {
      return; // an empty square pulls nothing, and the target does not pull itself
    }
    const tx = this.xs[this.target];
    const ty = this.ys[this.target];
    if (square.body >= 0) {
      const b = square.body;
      this.pull(this.masses[b], this.xs[b] - tx, this.ys[b] - ty);
      this.plane.mark(b, 'visited');
      this.tracePull();
      return;
    }
    const cx = square.massX / square.mass;
    const cy = square.massY / square.mass;
    const dx = cx - tx;
    const dy = cy - ty;
    const d2 = dx * dx + dy * dy;
    const side = square.size;
    // Far enough when side / distance < theta; squared, so no square root is needed. A square that holds the
    // target is always opened: its centre of mass includes the target itself.
    if (!square.holds(tx, ty) && side * side < this.theta * this.theta * d2) {
      this.pull(square.mass, dx, dy);
      this.draw('group', square, 'done');
      const inside: number[] = [];
      this.collect(square, inside);
      this.plane.markAll(inside, 'tree');
      const centre = this.plane.add(cx, cy, null, 'diamond');
      this.plane.mark(centre, 'done');
      this.tracePull();
      return;
    }
    this.draw('opened', square, 'frontier');
    for (const child of square.children) {
      this.visit(child);
    }
  }

  pull(mass: number, dx: number, dy: number): void {
    const d2 = dx * dx + dy * dy;
    this.ax += (mass * dx) / d2;
    this.ay += (mass * dy) / d2;
    this.interactions++;
  }

  tracePull(): void {
    const tx = this.xs[this.target];
    const ty = this.ys[this.target];
    this.plane.path('force', [[tx, ty], [tx + this.arrow * this.ax, ty + this.arrow * this.ay]], false, 'path');
    this.t.set('interactions', this.interactions);
  }

  /** The bodies in a square, untraced, in tree order. */
  collect(square: Square, out: number[]): void {
    if (square.body >= 0) {
      out.push(square.body);
    }
    for (const child of square.children) {
      this.collect(child, out);
    }
  }
}

interface Input {
  size: number;
  bodies: [number, number, number][];
  target: number;
  theta: number;
  arrow: number;
}

export function run(input: Input, t: Tracer): void {
  const size = input.size;
  const plane = t.plane('plane', { x_min: 0, x_max: size, y_min: 0, y_max: size });
  t.legend('active', 'Target');
  t.legend('visited', 'Pulls directly');
  t.legend('tree', 'Pulls as a group');
  t.legend('frontier', 'Opened');
  t.legend('done', 'Centre of mass');
  const xs = input.bodies.map((b) => b[0]);
  const ys = input.bodies.map((b) => b[1]);
  const masses = input.bodies.map((b) => b[2]);
  const target = input.target;
  const theta = input.theta;
  t.set('theta', theta);
  const tree = new BarnesHut(t, plane, xs, ys, masses, size);
  for (let b = 0; b < xs.length; b++) {
    // past 26 bodies the labels would crowd the picture
    plane.add(xs[b], ys[b], xs.length <= 26 ? `${name(b)} (${masses[b]})` : null);
    tree.insert(b);
  }
  plane.mark(target, 'active');
  t.set('direct sum', xs.length - 1);
  let ex = 0.0;
  let ey = 0.0;
  for (let b = 0; b < xs.length; b++) {
    // the exact sum over every other body, for comparison
    if (b !== target) {
      const dx = xs[b] - xs[target];
      const dy = ys[b] - ys[target];
      const d2 = dx * dx + dy * dy;
      ex += (masses[b] * dx) / d2;
      ey += (masses[b] * dy) / d2;
    }
  }
  const arrow = input.arrow;
  plane.path('exact', [[xs[target], ys[target]], [xs[target] + arrow * ex, ys[target] + arrow * ey]], false, 'pivot');
  t.set('exact x', ex);
  t.set('exact y', ey);
  t.set('interactions', 0);
  const [ax, ay] = tree.force(target, theta, arrow);
  t.set('force x', ax);
  t.set('force y', ay);
}
