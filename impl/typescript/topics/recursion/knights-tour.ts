// Knight's tour: visit every square once with a knight, always moving to the square with the fewest onward moves.
//
// That rule, Warnsdorff's, almost never meets a dead end. When it does, the search backs up and tries
// the next square in the same order.
import type { TracedGrid, Tracer } from '#algoviz';

// The eight knight moves, clockwise from two up and one right. Ties between squares are broken in this order.
const MOVES: [number, number][] = [[-2, 1], [-1, 2], [1, 2], [2, 1], [2, -1], [1, -2], [-1, -2], [-2, -1]];

/** Searches for a tour of an n-by-n board, numbering the squares in the order the knight visits them. */
class KnightsTour {
  private readonly board: TracedGrid;
  private readonly t: Tracer;
  private readonly n: number;
  private readonly visited: boolean[][];
  private backtracks = 0;

  constructor(board: TracedGrid, t: Tracer) {
    this.board = board;
    this.t = t;
    this.n = board.rows();
    this.visited = Array.from({ length: this.n }, () => new Array<boolean>(this.n).fill(false));
  }

  /** Is (r, c) on the board and not visited yet? */
  free(r: number, c: number): boolean {
    return r >= 0 && r < this.n && c >= 0 && c < this.n && !this.visited[r][c];
  }

  /** How many free squares a knight standing on (r, c) could jump to. */
  onward(r: number, c: number): number {
    let count = 0;
    for (const [dr, dc] of MOVES) {
      if (this.free(r + dr, c + dc)) {
        count += 1;
      }
    }
    return count;
  }

  /** The knight makes its move-th jump to (r, c). Complete the tour from there, or return false. */
  visit(r: number, c: number, move: number): boolean {
    const board = this.board;
    this.visited[r][c] = true;
    board.set(r, c, move);
    if (move === this.n * this.n) {
      board.mark(r, c, 'path'); // the last square: every square has its number
      return true;
    }
    board.mark(r, c, 'active');

    // Warnsdorff's rule: look at every free square in reach and count its onward moves.
    const candidates: [number, number, number][] = []; // (onward moves, row, column), in the order of MOVES
    for (const [dr, dc] of MOVES) {
      if (this.free(r + dr, c + dc)) {
        const degree = this.onward(r + dr, c + dc);
        board.set(r + dr, c + dc, degree); // shown on the empty square until the choice is made
        candidates.push([degree, r + dr, c + dc]);
      }
    }
    // Fewest onward moves first; the sort is stable, so ties keep the order of MOVES.
    candidates.sort((x, y) => x[0] - y[0]);
    for (const [, nr, nc] of candidates) {
      board.clear(nr, nc);
    }
    if (candidates.length === 0) {
      board.mark(r, c, 'rejected'); // a dead end before the board is full
    }

    for (const [, nr, nc] of candidates) {
      board.mark(r, c, 'visited');
      if (this.visit(nr, nc, move + 1)) {
        return true;
      }
      this.backtracks += 1; // back here: try the next square in the same order
      this.t.set('backtracks', this.backtracks);
      board.mark(r, c, 'active');
    }

    // Every square in reach led to a dead end: take this jump back.
    this.visited[r][c] = false;
    board.clear(r, c);
    board.mark(r, c, 'idle');
    return false;
  }
}

/** Look for a tour of the board starting at (row, col). The board's cells end up holding the move numbers. */
export function knightsTour(board: TracedGrid, t: Tracer, row: number, col: number): boolean {
  const tour = new KnightsTour(board, t);
  const found = tour.visit(row, col, 1);
  if (found) {
    board.mark(row, col, 'path');
  } else {
    t.note('Every order has been tried: there is no tour from this square');
  }
  return found;
}

export function run(input: { n: number; start: [number, number] }, t: Tracer): void {
  const n = input.n;
  const rows: string[] = [];
  const cols: string[] = [];
  for (let r = 0; r < n; r++) {
    rows.push(String(n - r));
  }
  for (let c = 0; c < n; c++) {
    cols.push(String.fromCharCode('a'.charCodeAt(0) + c));
  }
  const board = t.table('board', rows, cols);
  t.legend('active', 'Knight');
  t.legend('visited', 'Visited');
  t.legend('rejected', 'Dead end');
  t.legend('path', 'First and last square');
  knightsTour(board, t, input.start[0], input.start[1]);
}
