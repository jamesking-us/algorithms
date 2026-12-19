// Maximal square: the largest square of 1s in a 0/1 matrix, from the squares that end one step up and left.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** Return [side, row, col]: the side of a largest all-1 square and the cell at its bottom-right corner. */
export function maximalSquare(matrix: TracedGrid, t: Tracer): [number, number, number] {
  const rows = matrix.rows();
  const cols = matrix.cols();
  const rowLabels: string[] = [];
  for (let r = 0; r < rows; r++) {
    rowLabels.push(String(r));
  }
  const colLabels: string[] = [];
  for (let c = 0; c < cols; c++) {
    colLabels.push(String(c));
  }
  const side = t.table('side', rowLabels, colLabels);
  let best = 0;
  let bestR = -1;
  let bestC = -1;
  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      if (matrix.get(r, c) === 0) {
        side.set(r, c, 0); // no square can end on a 0
        continue;
      }
      if (r === 0 || c === 0) {
        side.set(r, c, 1); // on the top or left edge only the 1 by 1 square fits
      } else {
        const up = side.get(r - 1, c);
        const left = side.get(r, c - 1);
        const diagonal = side.get(r - 1, c - 1);
        // The square ending here is one bigger than the smallest of the three it overlaps.
        side.set(r, c, 1 + Math.min(up, left, diagonal));
      }
      if (side.value(r, c) > best) {
        best = side.value(r, c);
        bestR = r;
        bestC = c;
        t.set('largest side', best);
      }
    }
  }

  if (best === 0) {
    t.note('The matrix holds no 1: there is no square');
    return [0, -1, -1];
  }
  side.mark(bestR, bestC, 'done');
  for (let r = bestR - best + 1; r <= bestR; r++) {
    for (let c = bestC - best + 1; c <= bestC; c++) {
      matrix.mark(r, c, 'path');
    }
  }
  return [best, bestR, bestC];
}

export function run(input: { matrix: GridSpec }, t: Tracer): void {
  maximalSquare(t.grid('matrix', input.matrix), t);
}
