// QR decomposition by Gram-Schmidt: factor A into Q, whose columns are orthonormal, times an upper triangle R.
//
// Take the columns of A in order. Scale the first to length 1: that is q1, and its old length is r11.
// Subtract from every later column its component along q1, recording the amounts in the first row of R.
// What is left of the second column is perpendicular to q1; scale it to length 1 for q2, and so on. This
// is the modified form, which removes each q from the remaining columns as soon as it is known, and loses
// less orthogonality to rounding than the classical form, which projects each column onto all earlier q
// at once.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const EPSILON = 1e-9; // a column shorter than this, once the earlier directions are removed, counts as zero

/**
 * The square root by Newton's iteration.
 *
 * Written out, with a fixed number of steps, so that all four languages of this site compute
 * exactly the same digits. In your own code, call the library's sqrt.
 */
function squareRoot(value: number): number {
  if (value <= 0.0) {
    return 0.0;
  }
  let root = (value + 1.0) / 2.0; // never below the true root
  for (let i = 0; i < 60; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

/** Draw column k of q as an arrow from the origin (only when the columns live in the plane). */
function showColumn(plane: TracedPlane | null, q: TracedGrid, k: number, state: string): void {
  if (plane !== null) {
    plane.path(`column ${k + 1}`, [[0.0, 0.0], [q.realValue(0, k), q.realValue(1, k)]], false, state);
  }
}

/**
 * Factor in place: q holds A on entry and Q on return, and r receives R.
 *
 * Return false if the columns are linearly dependent, so that some column has nothing left once the
 * directions before it are removed.
 */
function gramSchmidt(q: TracedGrid, r: TracedGrid, plane: TracedPlane | null, t: Tracer): boolean {
  const m = q.rows();
  const n = q.cols();
  for (let k = 0; k < n; k++) {
    // The length of what is left of column k.
    let total = 0.0;
    for (let i = 0; i < m; i++) {
      const entry = q.getReal(i, k);
      total += entry * entry;
    }
    const length = squareRoot(total);
    r.setReal(k, k, length);
    if (length < EPSILON) {
      r.mark(k, k, 'rejected');
      t.note(`Column ${k + 1} is a combination of the columns before it: nothing is left to scale`);
      return false;
    }
    for (let i = 0; i < m; i++) {
      const entry = q.getReal(i, k);
      q.setReal(i, k, entry / length);
    }
    for (let i = 0; i < m; i++) {
      q.mark(i, k, 'done');
    }
    showColumn(plane, q, k, 'done');
    // Remove the direction q_k from every later column, recording how much of it each had.
    for (let j = k + 1; j < n; j++) {
      let dot = 0.0;
      for (let i = 0; i < m; i++) {
        const unit = q.realValue(i, k);
        const entry = q.getReal(i, j);
        dot += unit * entry;
      }
      r.setReal(k, j, dot);
      for (let i = 0; i < m; i++) {
        const unit = q.realValue(i, k);
        const entry = q.realValue(i, j);
        q.setReal(i, j, entry - dot * unit);
      }
      showColumn(plane, q, j, 'active');
    }
  }
  return true;
}

/**
 * Fill product with QᵀQ, which is the identity when the columns of Q are orthonormal; return the largest
 * distance of any entry from the identity's.
 */
function checkOrthonormal(q: TracedGrid, product: TracedGrid): number {
  const m = q.rows();
  const n = q.cols();
  let worst = 0.0;
  for (let a = 0; a < n; a++) {
    for (let b = 0; b < n; b++) {
      let dot = 0.0;
      for (let i = 0; i < m; i++) {
        dot += q.realValue(i, a) * q.realValue(i, b);
      }
      product.setReal(a, b, dot);
      const expected = a === b ? 1.0 : 0.0;
      worst = Math.max(worst, Math.abs(dot - expected));
    }
  }
  return worst;
}

interface Input {
  matrix: number[][];
  plane?: PlaneSpec;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Orthonormal');
  const matrix = input.matrix;
  const m = matrix.length;
  const n = matrix[0].length;
  const rows: string[] = [];
  for (let i = 0; i < m; i++) {
    rows.push(String(i + 1));
  }
  const columns: string[] = [];
  for (let j = 0; j < n; j++) {
    columns.push(String(j + 1));
  }
  t.grid('A', { values: matrix, row_labels: rows, col_labels: columns });
  const q = t.grid('Q', { values: matrix, row_labels: rows, col_labels: columns });
  const r = t.table('R', columns, columns);
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < i; j++) {
      r.setReal(i, j, 0.0); // R is upper triangular: nothing below the diagonal
    }
  }
  let plane: TracedPlane | null = null;
  if (m === 2 && input.plane !== undefined) {
    plane = t.plane('columns', input.plane);
    for (let j = 0; j < n; j++) {
      plane.path(`A column ${j + 1}`, [[0.0, 0.0], [matrix[0][j], matrix[1][j]]]);
      showColumn(plane, q, j, 'active');
    }
  }
  if (gramSchmidt(q, r, plane, t)) {
    const product = t.table('QᵀQ', columns, columns);
    const worst = checkOrthonormal(q, product);
    t.set('largest error in QᵀQ', worst);
    t.note('QᵀQ is the identity: the columns of Q are orthonormal, and A = QR');
  }
}
