// LU decomposition: factor a matrix into a lower and an upper triangle once, then solve with it by substitution.
//
// Doolittle's form with partial pivoting: elimination turns A into the upper triangle U, the multiplier
// used to clear each entry is kept in the lower triangle L, and the rows are reordered so that each pivot
// is the largest available. Then PA = LU, and Ax = b is solved as Ly = Pb (forward substitution) followed
// by Ux = y (back substitution). A second right-hand side costs only the two substitutions.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

const EPSILON = 1e-9; // a pivot smaller than this counts as zero

/** Exchange the first `columns` entries of rows a and b. */
function swapRows(m: TracedGrid, a: number, b: number, columns: number): void {
  for (let j = 0; j < columns; j++) {
    const upper = m.realValue(a, j);
    const lower = m.realValue(b, j);
    m.setReal(a, j, lower);
    m.setReal(b, j, upper);
  }
}

/**
 * Factor in place: u holds A on entry and U on return, l receives L, and order[i] is the equation now in row i.
 *
 * Return false if the matrix is singular (no pivot can be found for some column).
 */
function decompose(u: TracedGrid, l: TracedGrid, order: TracedArray, t: Tracer): boolean {
  const n = u.rows();
  for (let i = 0; i < n; i++) {
    l.setReal(i, i, 1.0); // Doolittle's choice: L has ones on its diagonal
  }
  for (let k = 0; k < n; k++) {
    // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
    let pivotRow = k;
    let largest = Math.abs(u.getReal(k, k));
    for (let i = k + 1; i < n; i++) {
      const size = Math.abs(u.getReal(i, k));
      if (size > largest) {
        pivotRow = i;
        largest = size;
      }
    }
    if (largest < EPSILON) {
      for (let i = k; i < n; i++) {
        u.mark(i, k, 'rejected');
      }
      t.note(`Column ${k + 1} has no usable pivot: the matrix is singular and has no LU factors with a nonzero diagonal`);
      return false;
    }
    if (pivotRow !== k) {
      t.note(`Swap rows ${k + 1} and ${pivotRow + 1}, in U and in the part of L already filled`);
      swapRows(u, k, pivotRow, n);
      swapRows(l, k, pivotRow, k);
      order.swap(k, pivotRow);
    }
    u.mark(k, k, 'pivot');
    const pivot = u.realValue(k, k);
    // Clear column k below the pivot, and remember each multiplier in L.
    for (let i = k + 1; i < n; i++) {
      const factor = u.getReal(i, k) / pivot;
      l.setReal(i, k, factor);
      for (let j = k + 1; j < n; j++) {
        const above = u.getReal(k, j);
        const here = u.getReal(i, j);
        u.setReal(i, j, here - factor * above);
      }
      u.setReal(i, k, 0.0);
    }
    u.mark(k, k, 'done');
  }
  return true;
}

/** Solve with the factors. vectors has columns b, Pb, y and x, one row per equation; b is filled in. */
function solve(u: TracedGrid, l: TracedGrid, order: TracedArray, vectors: TracedGrid): number[] {
  const n = u.rows();
  for (let i = 0; i < n; i++) {
    const source = order.get(i) - 1;
    const entry = vectors.getReal(source, 0);
    vectors.setReal(i, 1, entry); // Pb: b in the pivoted order
  }
  // Forward substitution, Ly = Pb, top row first. L has ones on its diagonal, so nothing is divided.
  for (let i = 0; i < n; i++) {
    let total = vectors.getReal(i, 1);
    for (let j = 0; j < i; j++) {
      const entry = l.getReal(i, j);
      const known = vectors.getReal(j, 2);
      total -= entry * known;
    }
    vectors.setReal(i, 2, total);
  }
  // Back substitution, Ux = y, bottom row first.
  const x = new Array<number>(n).fill(0.0);
  for (let i = n - 1; i >= 0; i--) {
    let total = vectors.getReal(i, 2);
    for (let j = i + 1; j < n; j++) {
      const entry = u.getReal(i, j);
      const known = vectors.getReal(j, 3);
      total -= entry * known;
    }
    x[i] = total / u.getReal(i, i);
    vectors.setReal(i, 3, x[i]);
    vectors.mark(i, 3, 'done');
  }
  return x;
}

interface Input {
  matrix: number[][];
  b: number[];
}

export function run(input: Input, t: Tracer): void {
  const matrix = input.matrix;
  const n = matrix.length;
  const labels = matrix.map((_, i) => String(i + 1));
  const u = t.grid('U', { values: matrix, row_labels: labels, col_labels: labels });
  const l = t.table('L', labels, labels);
  const order = t.array('order', matrix.map((_, i) => i + 1));
  const vectors = t.table('vectors', labels, ['b', 'Pb', 'y', 'x']);
  for (let i = 0; i < n; i++) {
    vectors.setReal(i, 0, input.b[i]);
  }
  if (decompose(u, l, order, t)) {
    solve(u, l, order, vectors);
  }
}
