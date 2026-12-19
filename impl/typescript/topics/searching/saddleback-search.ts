// Saddleback search: find a value in a matrix whose rows and columns are sorted, from the top-right corner.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/**
 * Return [row, column] of target in m, or [-1, -1] if it is absent.
 *
 * Every row of m rises from left to right and every column rises from top to bottom.
 */
export function saddlebackSearch(m: TracedGrid, t: Tracer, target: number): [number, number] {
  t.set('target', target);
  let r = 0;
  let c = m.cols() - 1;
  while (r < m.rows() && c >= 0) {
    const value = m.get(r, c);
    if (value === target) {
      m.mark(r, c, 'path');
      return [r, c];
    }
    if (value > target) {
      // Everything below in this column is larger still: rule the column out.
      for (let below = r; below < m.rows(); below++) {
        m.mark(below, c, 'rejected');
      }
      c -= 1;
    } else {
      // Everything to the left in this row is smaller still: rule the row out.
      for (let left = c; left > -1; left--) {
        m.mark(r, left, 'rejected');
      }
      r += 1;
    }
  }
  t.note('The search walked off the matrix: the target is not in it');
  return [-1, -1];
}

export function run(input: { matrix: GridSpec; target: number }, t: Tracer): void {
  saddlebackSearch(t.grid('matrix', input.matrix), t, input.target);
}
