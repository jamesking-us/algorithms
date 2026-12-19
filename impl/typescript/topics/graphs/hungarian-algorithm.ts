// Hungarian algorithm: give each worker one job at the least total cost, by reducing a cost table until enough zeros line up.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** Take each row's smallest entry away from the whole row. */
function reduceRows(table: TracedGrid): void {
  const n = table.rows();
  for (let r = 0; r < n; r++) {
    let smallest = table.get(r, 0);
    for (let c = 1; c < n; c++) {
      const value = table.get(r, c);
      smallest = Math.min(smallest, value);
    }
    if (smallest > 0) {
      for (let c = 0; c < n; c++) {
        table.set(r, c, table.value(r, c) - smallest);
      }
    }
  }
}

/** Take each column's smallest entry away from the whole column. */
function reduceColumns(table: TracedGrid): void {
  const n = table.rows();
  for (let c = 0; c < n; c++) {
    let smallest = table.get(0, c);
    for (let r = 1; r < n; r++) {
      const value = table.get(r, c);
      smallest = Math.min(smallest, value);
    }
    if (smallest > 0) {
      for (let r = 0; r < n; r++) {
        table.set(r, c, table.value(r, c) - smallest);
      }
    }
  }
}

/**
 * As many zeros as possible with no two in the same row or column: a largest matching of rows to columns.
 *
 * Returns the column matched to each row and the row matched to each column, -1 where there is none.
 * Each row in turn looks for a free column, moving earlier rows to other zeros if it must.
 */
function matchZeros(table: TracedGrid): [number[], number[]] {
  const n = table.rows();
  const colOf = new Array<number>(n).fill(-1);
  const rowOf = new Array<number>(n).fill(-1);

  const place = (r: number, tried: boolean[]): boolean => {
    for (let c = 0; c < n; c++) {
      if (table.value(r, c) === 0 && !tried[c]) {
        tried[c] = true;
        if (rowOf[c] === -1 || place(rowOf[c], tried)) {
          colOf[r] = c;
          rowOf[c] = r;
          return true;
        }
      }
    }
    return false;
  };

  for (let r = 0; r < n; r++) {
    place(r, new Array<boolean>(n).fill(false));
  }
  return [colOf, rowOf];
}

/**
 * The fewest lines through rows and columns that cover every zero (König's construction).
 *
 * Start from the rows without a matched zero. From a reached row, every zero leads to its
 * column; from a reached column, its matched zero leads back to a row. The lines are the
 * rows not reached and the columns reached: one line through each matched zero.
 */
function coverZeros(table: TracedGrid, colOf: number[], rowOf: number[]): [boolean[], boolean[]] {
  const n = table.rows();
  const reachedRow = colOf.map((c) => c === -1);
  const reachedCol = new Array<boolean>(n).fill(false);
  const work: number[] = [];
  for (let r = 0; r < n; r++) {
    if (reachedRow[r]) {
      work.push(r);
    }
  }
  for (const r of work) { // the list grows while it is being read
    for (let c = 0; c < n; c++) {
      if (table.value(r, c) === 0 && !reachedCol[c]) {
        reachedCol[c] = true;
        const back = rowOf[c]; // never -1: a free column here would extend the matching
        reachedRow[back] = true;
        work.push(back);
      }
    }
  }
  return [reachedRow.map((reached) => !reached), reachedCol];
}

/**
 * Return the job given to each worker in a cheapest assignment, and its total cost.
 *
 * `costs` holds what each worker (row) charges for each job (column). `table` starts as a
 * copy of it and is reduced in place: an assignment that is cheapest for one is cheapest for the other.
 */
export function assign(costs: TracedGrid, table: TracedGrid, t: Tracer): [number[], number] {
  const n = table.rows();
  reduceRows(table);
  reduceColumns(table);

  let colOf: number[];
  for (;;) {
    let rowOf: number[];
    [colOf, rowOf] = matchZeros(table);
    let matched = 0;
    for (let r = 0; r < n; r++) {
      if (colOf[r] !== -1) {
        table.mark(r, colOf[r], 'frontier');
        matched += 1;
      }
    }
    t.set('independent zeros', matched);
    if (matched === n) {
      break;
    }

    const [coveredRow, coveredCol] = coverZeros(table, colOf, rowOf);
    t.note(`${matched} lines cover every zero, fewer than ${n}: the zeros cannot yet give everyone a job`);
    for (let r = 0; r < n; r++) {
      for (let c = 0; c < n; c++) {
        if ((coveredRow[r] || coveredCol[c]) && colOf[r] !== c) {
          table.mark(r, c, 'rejected');
        }
      }
    }

    let smallest = -1;
    let smallestR = 0;
    let smallestC = 0;
    for (let r = 0; r < n; r++) {
      for (let c = 0; c < n; c++) {
        if (!coveredRow[r] && !coveredCol[c]) {
          const value = table.get(r, c);
          if (smallest === -1 || value < smallest) {
            smallest = value;
            smallestR = r;
            smallestC = c;
          }
        }
      }
    }
    table.mark(smallestR, smallestC, 'pivot');
    t.set('smallest uncovered', smallest);

    // Take it from every uncovered entry and give it to every entry under two lines.
    for (let r = 0; r < n; r++) {
      for (let c = 0; c < n; c++) {
        if (!coveredRow[r] && !coveredCol[c]) {
          table.set(r, c, table.value(r, c) - smallest);
        } else if (coveredRow[r] && coveredCol[c]) {
          table.set(r, c, table.value(r, c) + smallest);
        }
      }
    }
    for (let r = 0; r < n; r++) {
      for (let c = 0; c < n; c++) {
        if (coveredRow[r] || coveredCol[c] || (r === smallestR && c === smallestC)) {
          table.mark(r, c, 'idle');
        }
      }
    }
  }

  let total = 0;
  for (let r = 0; r < n; r++) {
    table.mark(r, colOf[r], 'done');
    costs.mark(r, colOf[r], 'done');
    total += costs.get(r, colOf[r]);
  }
  t.set('total cost', total);
  return [colOf, total];
}

export function run(input: { costs: GridSpec }, t: Tracer): void {
  const costs = t.grid('costs', input.costs);
  const table = t.grid('reduced', input.costs);
  assign(costs, table, t);
}
