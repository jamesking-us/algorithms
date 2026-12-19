// Support vector machine: the line between two classes with the widest margin, found by sequential minimal optimisation.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const TOLERANCE = 0.001; // stop when no pair of points breaks the optimality conditions by more than this

/** Two points on the line w1·x + w2·y + b = level, on opposite edges of the plane. None if there is no line. */
function line(plane: TracedPlane, w1: number, w2: number, b: number, level: number): [number, number][] {
  if (w1 === 0.0 && w2 === 0.0) {
    return [];
  }
  if (Math.abs(w2) >= Math.abs(w1)) {
    // closer to horizontal: one end on the left edge, one on the right
    return [
      [plane.xMin(), (level - b - w1 * plane.xMin()) / w2],
      [plane.xMax(), (level - b - w1 * plane.xMax()) / w2],
    ];
  }
  return [
    [(level - b - w2 * plane.yMin()) / w1, plane.yMin()],
    [(level - b - w2 * plane.yMax()) / w1, plane.yMax()],
  ];
}

/**
 * A linear support vector machine trained in its dual form.
 *
 * Each point k has a class y_k of +1 or -1 and a multiplier alpha_k between 0 and C, and the
 * multipliers always balance: Σ alpha_k·y_k = 0. The line is w·p + b = 0 with
 * w = Σ alpha_k·y_k·p_k, so only points with alpha above zero, the support vectors, shape it.
 */
class Machine {
  readonly plane: TracedPlane;
  readonly alphas: TracedGrid;
  readonly t: Tracer;
  readonly points: number[];
  readonly signs: number[];
  readonly c: number;
  readonly alpha: number[];
  w1 = 0.0;
  w2 = 0.0;
  b = 0.0;
  readonly markers: number[]; // the diamond over each support vector, or -1

  constructor(plane: TracedPlane, alphas: TracedGrid, t: Tracer, points: number[], signs: number[], c: number) {
    this.plane = plane;
    this.alphas = alphas;
    this.t = t;
    this.points = points;
    this.signs = signs;
    this.c = c;
    this.alpha = new Array<number>(points.length).fill(0.0);
    this.markers = new Array<number>(points.length).fill(-1);
  }

  /** The kernel: here the plain dot product of two points. */
  dot(i: number, j: number): number {
    return (
      this.plane.x(this.points[i]) * this.plane.x(this.points[j]) + this.plane.y(this.points[i]) * this.plane.y(this.points[j])
    );
  }

  /** The b that would put point k exactly on its own margin line: y_k - w·p_k. */
  offset(k: number): number {
    return this.signs[k] - (this.w1 * this.plane.x(this.points[k]) + this.w2 * this.plane.y(this.points[k]));
  }

  /** w·p + b for point k: positive on the +1 side of the line. */
  score(k: number): number {
    return this.w1 * this.plane.x(this.points[k]) + this.w2 * this.plane.y(this.points[k]) + this.b;
  }

  /** Whether alpha_k·y_k may grow: alpha_k is below C for a +1 point, above 0 for a -1 point. */
  canRaise(k: number): boolean {
    return this.signs[k] > 0 ? this.alpha[k] < this.c : this.alpha[k] > 0.0;
  }

  /** Whether alpha_k·y_k may shrink. */
  canLower(k: number): boolean {
    return this.signs[k] > 0 ? this.alpha[k] > 0.0 : this.alpha[k] < this.c;
  }

  /**
   * The maximal violating pair: of the points free to move, i asks for the largest b and j for the smallest.
   *
   * At the optimum no point that may be raised asks for more than any point that may be
   * lowered, and b sits between the two. Returns i, j and what they ask for; -1 if there is none.
   */
  worstPair(): [number, number, number, number] {
    let i = -1;
    let j = -1;
    let high = 0.0;
    let low = 0.0;
    for (let k = 0; k < this.points.length; k++) {
      const value = this.offset(k);
      if (this.canRaise(k) && (i < 0 || value > high)) {
        i = k;
        high = value;
      }
      if (this.canLower(k) && (j < 0 || value < low)) {
        j = k;
        low = value;
      }
    }
    return [i, j, high, low];
  }

  /** Draw the line and the two margin lines, where the score is +1 and -1. */
  show(): void {
    this.plane.path('boundary', line(this.plane, this.w1, this.w2, this.b, 0.0), false, 'path');
    this.plane.path('margin +1', line(this.plane, this.w1, this.w2, this.b, 1.0));
    this.plane.path('margin -1', line(this.plane, this.w1, this.w2, this.b, -1.0));
  }

  /** Put a diamond over point k while it is a support vector, and take it away when it stops being one. */
  markSupport(k: number): void {
    if (this.alpha[k] > 0.0 && this.markers[k] < 0) {
      this.markers[k] = this.plane.add(this.plane.x(this.points[k]), this.plane.y(this.points[k]), null, 'diamond');
      this.plane.group(this.markers[k], Math.floor((this.signs[k] + 1) / 2));
    } else if (this.alpha[k] === 0.0 && this.markers[k] >= 0) {
      this.plane.remove(this.markers[k]);
      this.markers[k] = -1;
    }
  }

  /** Move alpha_i and alpha_j together, keeping Σ alpha·y = 0, as far as helps and the limits 0 and C allow. */
  step(i: number, j: number, high: number, low: number): void {
    // Along this direction w changes by d·(p_i - p_j), and the objective is a parabola in d.
    let curvature = this.dot(i, i) + this.dot(j, j) - 2.0 * this.dot(i, j);
    if (curvature <= 0.0) {
      curvature = 1e-12; // two points in the same place: the objective is a straight line, so go to a limit
    }
    let d = (high - low) / curvature;
    const roomI = this.signs[i] > 0 ? this.c - this.alpha[i] : this.alpha[i];
    const roomJ = this.signs[j] > 0 ? this.alpha[j] : this.c - this.alpha[j];
    d = Math.min(d, roomI, roomJ);

    this.alpha[i] = this.alpha[i] + this.signs[i] * d;
    this.alpha[j] = this.alpha[j] - this.signs[j] * d;
    if (d === roomI) {
      this.alpha[i] = this.signs[i] > 0 ? this.c : 0.0; // land exactly on the limit
    }
    if (d === roomJ) {
      this.alpha[j] = this.signs[j] > 0 ? 0.0 : this.c;
    }
    this.alphas.setReal(0, i, this.alpha[i]);
    this.alphas.setReal(0, j, this.alpha[j]);
    this.w1 += d * (this.plane.x(this.points[i]) - this.plane.x(this.points[j]));
    this.w2 += d * (this.plane.y(this.points[i]) - this.plane.y(this.points[j]));
  }

  /** Improve the worst pair until no pair breaks the conditions by more than the tolerance. Whether that happened. */
  train(maxSteps: number): boolean {
    for (let steps = 0; steps <= maxSteps; steps++) {
      const [i, j, high, low] = this.worstPair();
      if (i >= 0 && j >= 0) {
        this.b = (high + low) / 2.0; // b halfway between what the two sides ask for
      }
      if (steps > 0) {
        this.show();
      }
      if (i < 0 || j < 0 || high - low < TOLERANCE) {
        return true;
      }
      if (steps === maxSteps) {
        return false;
      }
      this.t.set('violation', high - low);
      this.plane.pair(this.points[i], this.points[j]);
      this.step(i, j, high, low);
      this.markSupport(i);
      this.markSupport(j);
    }
    return false;
  }

  supportVectors(): number {
    return this.alpha.filter((a) => a > 0.0).length;
  }

  /** Points on the wrong side of the line, or on it. */
  trainingErrors(): number {
    let errors = 0;
    for (let k = 0; k < this.points.length; k++) {
      if (this.signs[k] * this.score(k) <= 0.0) {
        errors += 1;
      }
    }
    return errors;
  }
}

interface Input {
  plane: PlaneSpec;
  points: [number, number, number][];
  c: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const points: number[] = [];
  const signs: number[] = [];
  for (const [x, y, label] of input.points) {
    const point = plane.add(x, y, String(points.length + 1));
    plane.group(point, label);
    points.push(point);
    signs.push(label === 1 ? 1 : -1);
  }
  const alphas = t.table(
    'alpha',
    ['alpha'],
    points.map((_, k) => String(k + 1)),
  );
  t.set('C', input.c);

  const machine = new Machine(plane, alphas, t, points, signs, input.c);
  if (!machine.train(input.max_steps)) {
    t.note(`Stopped at the limit of ${input.max_steps} steps: some pair still breaks the conditions`);
  }
  t.set('violation', null);
  t.set('support vectors', machine.supportVectors());
  t.set('training errors', machine.trainingErrors());
}
