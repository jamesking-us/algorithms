// Minimum path sum: the cheapest way across a grid of costs, moving only right or down.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** Return the cells, as numbers, of a cheapest path from the top left corner to the bottom right one. */
export function minimumPathSum(cost: TracedGrid, t: Tracer): number[] {
  const rows = cost.rows();
  const cols = cost.cols();
  const rowLabels: string[] = [];
  for (let r = 0; r < rows; r++) {
    rowLabels.push(String(r));
  }
  const colLabels: string[] = [];
  for (let c = 0; c < cols; c++) {
    colLabels.push(String(c));
  }
  const total = t.table('total', rowLabels, colLabels);
  // total[r][c]: the cost of the cheapest path from the top left corner to (r, c), both ends included

  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      const here = cost.get(r, c);
      if (r === 0 && c === 0) {
        total.set(r, c, here);
      } else if (r === 0) {
        const left = total.get(r, c - 1);
        total.set(r, c, left + here); // the top row is reached only from the left
      } else if (c === 0) {
        const above = total.get(r - 1, c);
        total.set(r, c, above + here); // the left column is reached only from above
      } else {
        const above = total.get(r - 1, c);
        const left = total.get(r, c - 1);
        total.set(r, c, Math.min(above, left) + here);
      }
    }
  }
  t.set('cheapest', total.value(rows - 1, cols - 1));

  // Walk back from the bottom right corner, each time to the cheaper of the cells above and to the left.
  const path: number[] = [];
  let r = rows - 1;
  let c = cols - 1;
  while (true) {
    total.mark(r, c, 'path');
    cost.mark(r, c, 'path');
    path.push(cost.cell(r, c));
    if (r === 0 && c === 0) {
      break;
    }
    if (r === 0) {
      c--;
    } else if (c === 0) {
      r--;
    } else if (total.value(r - 1, c) <= total.value(r, c - 1)) {
      r--;
    } else {
      c--;
    }
  }
  path.reverse();
  return path;
}

export function run(input: { cost: GridSpec }, t: Tracer): void {
  minimumPathSum(t.grid('cost', input.cost), t);
}
