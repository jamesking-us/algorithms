// N-Queens: place n queens on an n-by-n board so that no two attack each other, by backtracking.
import type { TracedGrid, Tracer } from '#algoviz';

/** Return the column of the queen in each row for the first solution found, or [] if there is none. */
export function nQueens(n: number, t: Tracer): number[] {
  const rows: string[] = [];
  const cols: string[] = [];
  for (let r = 0; r < n; r++) {
    rows.push(String(r + 1));
  }
  for (let c = 0; c < n; c++) {
    cols.push(String.fromCharCode('a'.charCodeAt(0) + c));
  }
  const board = t.table('board', rows, cols);
  const queens: number[] = []; // queens[r] is the column of the queen in row r
  if (place(board, t, queens, 0)) {
    for (let row = 0; row < n; row++) {
      board.mark(row, queens[row], 'done');
    }
  } else {
    t.note('Every square of the first row has been tried: the queens do not fit');
  }
  return queens;
}

/** Put a queen in this row and in every row below it. Return false if that cannot be done. */
function place(board: TracedGrid, t: Tracer, queens: number[], row: number): boolean {
  t.enter('place', { row });
  const n = board.rows();
  if (row === n) {
    t.exit();
    return true; // every row has its queen
  }
  for (let col = 0; col < n; col++) {
    if (attacked(queens, row, col)) {
      board.mark(row, col, 'rejected');
      continue;
    }
    queens.push(col);
    board.set(row, col, 1);
    board.mark(row, col, 'active');
    if (place(board, t, queens, row + 1)) {
      t.exit();
      return true;
    }
    queens.pop(); // backtrack: the rows below cannot be completed with a queen here
    board.set(row, col, 0);
    board.mark(row, col, 'rejected');
  }
  for (let col = 0; col < n; col++) {
    board.mark(row, col, 'idle'); // the row is exhausted: wipe it before going back up
  }
  t.exit();
  return false;
}

/** Does a queen in an earlier row share this square's column or one of its diagonals? */
function attacked(queens: number[], row: number, col: number): boolean {
  for (const [r, c] of queens.entries()) {
    if (c === col || Math.abs(c - col) === row - r) {
      return true;
    }
  }
  return false;
}

export function run(input: { n: number }, t: Tracer): void {
  nQueens(input.n, t);
}
