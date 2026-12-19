// Simplex method: walk from corner to corner of the feasible region, each step improving the objective, until no neighbour is better.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const EPSILON = 1e-9; // entries closer to zero than this count as zero
const NAMES = ['x', 'y'];

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.floor(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

/** A constraint as text, such as "x + 2y <= 8". */
function describe(a: number, b: number, rhs: number): string {
  let text = '';
  const terms: [number, string][] = [[a, 'x'], [b, 'y']];
  for (const [coefficient, name] of terms) {
    if (coefficient === 0.0) {
      continue;
    }
    if (text !== '') {
      text += coefficient < 0.0 ? ' - ' : ' + ';
    } else if (coefficient < 0.0) {
      text += '-';
    }
    if (Math.abs(coefficient) !== 1.0) {
      text += decimal(Math.abs(coefficient));
    }
    text += name;
  }
  return text + ' <= ' + decimal(rhs);
}

/** Two points on the line a·x + b·y = rhs, on opposite edges of the plane. */
function line(plane: TracedPlane, a: number, b: number, rhs: number): [number, number][] {
  if (Math.abs(b) >= Math.abs(a)) {
    return [[plane.xMin(), (rhs - a * plane.xMin()) / b], [plane.xMax(), (rhs - a * plane.xMax()) / b]];
  }
  return [[(rhs - b * plane.yMin()) / a, plane.yMin()], [(rhs - b * plane.yMax()) / a, plane.yMax()]];
}

/** The part of a convex polygon where a·x + b·y <= rhs (one step of Sutherland-Hodgman clipping). */
function clip(polygon: [number, number][], a: number, b: number, rhs: number): [number, number][] {
  const kept: [number, number][] = [];
  for (let k = 0; k < polygon.length; k++) {
    const [px, py] = polygon[k];
    const [qx, qy] = polygon[(k + 1) % polygon.length];
    const pOver = a * px + b * py - rhs; // how far each end is past the line; <= 0 is inside
    const qOver = a * qx + b * qy - rhs;
    if (pOver <= 0.0) {
      kept.push([px, py]);
    }
    if ((pOver <= 0.0) !== (qOver <= 0.0)) {
      // Where the edge from p to q crosses the line. One end is inside and one is not,
      // so pOver - qOver is never 0, even for an edge lying along the line.
      const share = pOver / (pOver - qOver);
      kept.push([px + share * (qx - px), py + share * (qy - py)]);
    }
  }
  return kept;
}

/**
 * The tableau of a problem "maximise c·(x, y) subject to A·(x, y) <= b, x >= 0, y >= 0", with b >= 0.
 *
 * One row per constraint and a last row for the objective, z; one column each for x and y,
 * one slack column per constraint, and the right-hand side. Starting with every slack basic
 * puts the walk at the corner (0, 0).
 */
class Simplex {
  tableau: TracedGrid;
  t: Tracer;
  m: number;
  rhs: number;
  basis: number[];

  constructor(tableau: TracedGrid, t: Tracer, constraints: number[][], objective: number[]) {
    this.tableau = tableau;
    this.t = t;
    this.m = constraints.length;
    this.rhs = this.m + 2; // the column of the right-hand side
    this.basis = []; // which variable each row solves for: slack r to begin with
    for (let r = 0; r < this.m; r++) {
      this.basis.push(2 + r);
    }
    for (let r = 0; r < this.m; r++) {
      for (let c = 0; c <= this.rhs; c++) {
        let value = 0.0;
        if (c < 2) {
          value = constraints[r][c];
        } else if (c === 2 + r) {
          value = 1.0;
        } else if (c === this.rhs) {
          value = constraints[r][2];
        }
        tableau.setReal(r, c, value);
      }
    }
    // The objective row holds z - c·(x, y) = 0: a negative entry is a variable worth increasing.
    for (let c = 0; c <= this.rhs; c++) {
      tableau.setReal(this.m, c, c < 2 ? 0.0 - objective[c] : 0.0);
    }
  }

  variable(c: number): string {
    return c < 2 ? NAMES[c] : 's' + String(c - 1);
  }

  /** Where the walk is: each basic variable equals its row's right-hand side, the others are 0. */
  corner(): [number, number] {
    const at = [0.0, 0.0];
    for (let r = 0; r < this.m; r++) {
      if (this.basis[r] < 2) {
        at[this.basis[r]] = this.tableau.realValue(r, this.rhs);
      }
    }
    return [at[0], at[1]];
  }

  /** The column with the most negative entry in the objective row (Dantzig's rule), or -1 if none is negative. */
  entering(): number {
    let best = -1;
    let lowest = -EPSILON;
    for (let c = 0; c < this.rhs; c++) {
      const value = this.tableau.getReal(this.m, c);
      if (value < lowest) {
        best = c;
        lowest = value;
      }
    }
    return best;
  }

  /**
   * The ratio test: the row that limits how far the entering variable can grow, or -1 if nothing does.
   *
   * Only rows with a positive entry in the column limit it; the limit is rhs / entry. Of
   * equal limits the upper row wins.
   */
  leaving(column: number): number {
    let best = -1;
    let smallest = 0.0;
    for (let r = 0; r < this.m; r++) {
      const entry = this.tableau.getReal(r, column);
      if (entry > EPSILON) {
        const ratio = this.tableau.getReal(r, this.rhs) / entry;
        this.t.set('ratio', ratio);
        if (best < 0 || ratio < smallest) {
          best = r;
          smallest = ratio;
        }
      }
    }
    return best;
  }

  /** Make `column` basic in `row`: scale the row so the pivot is 1, then clear the column from every other row. */
  pivot(row: number, column: number): void {
    this.tableau.mark(row, column, 'pivot');
    const p = this.tableau.realValue(row, column);
    for (let c = 0; c <= this.rhs; c++) {
      this.tableau.setReal(row, c, this.tableau.realValue(row, c) / p);
    }
    for (let r = 0; r <= this.m; r++) {
      const factor = this.tableau.realValue(r, column);
      if (r === row || factor === 0.0) {
        continue;
      }
      for (let c = 0; c <= this.rhs; c++) {
        this.tableau.setReal(r, c, this.tableau.realValue(r, c) - factor * this.tableau.realValue(row, c));
      }
    }
    this.tableau.mark(row, column, 'idle');
    this.basis[row] = column;
    this.t.set('basis', this.basis.map((c) => this.variable(c)).join(', '));
  }
}

interface Input {
  constraints: number[][];
  objective: number[];
  plane: PlaneSpec;
  max_pivots: number;
}

export function run(input: Input, t: Tracer): void {
  const constraints = input.constraints;
  const objective = input.objective;
  const m = constraints.length;
  const plane = t.plane('feasible region', input.plane);

  // The feasible region: the plane's rectangle cut down by x >= 0, y >= 0 and every constraint.
  let region: [number, number][] = [[plane.xMin(), plane.yMin()], [plane.xMax(), plane.yMin()], [plane.xMax(), plane.yMax()], [plane.xMin(), plane.yMax()]];
  region = clip(region, -1.0, 0.0, 0.0);
  region = clip(region, 0.0, -1.0, 0.0);
  for (const [a, b, rhs] of constraints) {
    region = clip(region, a, b, rhs);
    plane.path(describe(a, b, rhs), line(plane, a, b, rhs));
  }
  plane.path('feasible region', region, true, 'done');

  const columns = [...NAMES];
  const rows: string[] = [];
  for (let r = 0; r < m; r++) {
    columns.push('s' + String(r + 1));
    rows.push('row ' + String(r + 1));
  }
  columns.push('rhs');
  rows.push('z');
  const tableau = t.table('tableau', rows, columns);
  const simplex = new Simplex(tableau, t, constraints, objective);
  t.set('basis', simplex.basis.map((c) => simplex.variable(c)).join(', '));
  const corner = plane.add(0.0, 0.0, 'corner', 'diamond');
  plane.path('route', [[0.0, 0.0]], false, 'path');
  // Every point of this line has the same objective value as the corner: the walk pushes it outwards.
  plane.path('objective', line(plane, objective[0], objective[1], 0.0), false, 'frontier');
  t.set('z', 0.0);

  for (let pivots = 0; pivots <= input.max_pivots; pivots++) {
    const column = simplex.entering();
    if (column < 0) {
      t.note('No entry of the objective row is negative: no neighbouring corner is better, so this one is optimal');
      plane.mark(corner, 'done');
      return;
    }
    if (pivots === input.max_pivots) {
      t.note(`Stopped at the limit of ${pivots} pivots`);
      return;
    }
    t.set('entering', simplex.variable(column));
    const row = simplex.leaving(column);
    t.set('ratio', null);
    if (row < 0) {
      // Nothing limits the entering variable: increase it for ever along this edge.
      const [x, y] = simplex.corner();
      let dx = column === 0 ? 1.0 : 0.0;
      let dy = column === 1 ? 1.0 : 0.0;
      for (let r = 0; r < m; r++) {
        if (simplex.basis[r] < 2) {
          const change = -tableau.realValue(r, column);
          if (simplex.basis[r] === 0) {
            dx = change;
          } else {
            dy = change;
          }
        }
      }
      const reach = (plane.xMax() - plane.xMin()) + (plane.yMax() - plane.yMin());
      plane.path('unbounded edge', [[x, y], [x + dx * reach, y + dy * reach]], false, 'rejected');
      plane.mark(corner, 'rejected');
      t.note(`No row limits ${simplex.variable(column)}: the objective grows without bound along this edge`);
      return;
    }
    t.set('leaving', simplex.variable(simplex.basis[row]));
    simplex.pivot(row, column);
    const [x, y] = simplex.corner();
    plane.move(corner, x, y);
    plane.extend('route', x, y);
    const z = tableau.realValue(m, simplex.rhs);
    plane.path('objective', line(plane, objective[0], objective[1], z), false, 'frontier');
    t.set('z', z);
  }
}
