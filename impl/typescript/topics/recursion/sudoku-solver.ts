// Sudoku solver: fill the empty cells one at a time, backtracking when a cell has no digit left.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** Fill every empty cell (value 0) of a 4x4 or 9x9 puzzle in place. Return false if it has no solution. */
export function solveSudoku(grid: TracedGrid, t: Tracer): boolean {
  for (let cell = 0; cell < grid.size(); cell++) {
    if (grid.value(grid.row(cell), grid.col(cell)) !== 0) {
      grid.markCell(cell, 'done'); // a given digit: it never changes
    }
  }
  const solved = solve(grid, t, 0);
  if (!solved) {
    t.note('Every digit has been tried in the first empty cell: the puzzle has no solution');
  }
  return solved;
}

/** Fill the empty cells numbered start and above, in reading order. */
function solve(grid: TracedGrid, t: Tracer, start: number): boolean {
  const cell = nextEmpty(grid, start);
  if (cell === grid.size()) {
    return true; // no empty cell is left
  }
  const r = grid.row(cell);
  const c = grid.col(cell);
  t.enter('solve', { r, c });
  grid.mark(r, c, 'active');
  for (let digit = 1; digit < grid.rows() + 1; digit++) {
    if (allowed(grid, r, c, digit)) {
      grid.set(r, c, digit);
      if (solve(grid, t, cell + 1)) {
        grid.mark(r, c, 'done');
        t.exit();
        return true;
      }
      grid.set(r, c, 0); // backtrack: the cells after this one cannot be filled
    }
  }
  grid.mark(r, c, 'idle');
  t.exit();
  return false;
}

/** The first empty cell numbered start or above, or the number of cells if there is none. */
function nextEmpty(grid: TracedGrid, start: number): number {
  let cell = start;
  while (cell < grid.size() && grid.value(grid.row(cell), grid.col(cell)) !== 0) {
    cell += 1;
  }
  return cell;
}

/** Is the digit absent from this cell's row, column and box? */
function allowed(grid: TracedGrid, r: number, c: number, digit: number): boolean {
  const n = grid.rows();
  const box = n === 4 ? 2 : 3;
  const top = r - (r % box);
  const left = c - (c % box);
  for (let k = 0; k < n; k++) {
    if (grid.value(r, k) === digit || grid.value(k, c) === digit) {
      return false;
    }
    if (grid.value(top + Math.floor(k / box), left + (k % box)) === digit) {
      return false;
    }
  }
  return true;
}

export function run(input: { grid: GridSpec }, t: Tracer): void {
  solveSudoku(t.grid('grid', input.grid), t);
}
