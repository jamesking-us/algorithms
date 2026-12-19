// The eight puzzle by A*: slide tiles into order, always expanding the board that looks cheapest to finish from.
import type { TracedGrid, Tracer } from '#algoviz';

const GOAL = [1, 2, 3, 4, 5, 6, 7, 8, 0]; // 0 is the blank
const ROW_STEP = [-1, 0, 1, 0]; // the blank moves up, right, down, left
const COL_STEP = [0, 1, 0, -1];

/** A board as one number, its tiles read row by row: 123456780 is the goal. */
function encode(tiles: number[]): number {
  let code = 0;
  for (const tile of tiles) {
    code = code * 10 + tile;
  }
  return code;
}

function decode(code: number): number[] {
  const tiles = new Array<number>(9).fill(0);
  for (let i = 8; i >= 0; i--) {
    tiles[i] = code % 10;
    code = Math.floor(code / 10);
  }
  return tiles;
}

/** A slide never changes whether the number of tile pairs out of order is even, and the goal has none. */
function solvable(tiles: number[]): boolean {
  let inversions = 0;
  for (let i = 0; i < 9; i++) {
    for (let j = i + 1; j < 9; j++) {
      if (tiles[i] !== 0 && tiles[j] !== 0 && tiles[i] > tiles[j]) {
        inversions += 1;
      }
    }
  }
  return inversions % 2 === 0;
}

/** How far every tile is from its place, in moves, ignoring that tiles block each other. */
function manhattan(tiles: number[]): number {
  let total = 0;
  for (let i = 0; i < 9; i++) {
    if (tiles[i] !== 0) {
      const home = tiles[i] - 1;
      total += Math.abs(Math.floor(i / 3) - Math.floor(home / 3)) + Math.abs((i % 3) - (home % 3));
    }
  }
  return total;
}

/** How many tiles are not in their place: each needs at least one move. */
function misplaced(tiles: number[]): number {
  let count = 0;
  for (let i = 0; i < 9; i++) {
    if (tiles[i] !== 0 && tiles[i] !== GOAL[i]) {
      count += 1;
    }
  }
  return count;
}

class EightPuzzle {
  readonly board: TracedGrid;
  readonly heuristic: string;
  readonly t: Tracer;
  readonly shown: number[]; // the tiles the board on screen holds

  constructor(board: TracedGrid, heuristic: string, t: Tracer) {
    this.board = board;
    this.heuristic = heuristic;
    this.t = t;
    this.shown = new Array<number>(9).fill(0);
    for (let i = 0; i < 9; i++) {
      this.shown[i] = board.value(Math.floor(i / 3), i % 3);
    }
  }

  estimate(tiles: number[]): number {
    return this.heuristic === 'manhattan' ? manhattan(tiles) : misplaced(tiles);
  }

  /** Put a board on screen, changing only the cells that differ. */
  show(tiles: number[]): void {
    for (let i = 0; i < 9; i++) {
      if (tiles[i] !== this.shown[i]) {
        if (tiles[i] === 0) {
          this.board.clear(Math.floor(i / 3), i % 3);
        } else {
          this.board.set(Math.floor(i / 3), i % 3, tiles[i]);
        }
        this.shown[i] = tiles[i];
      }
    }
  }

  /**
   * A*: expand boards in order of moves made so far plus estimated moves still to make.
   *
   * Both heuristics never overestimate, so the first time the goal is expanded its path is
   * as short as possible. Returns the boards from start to goal, as numbers.
   */
  search(start: number[]): number[] {
    const t = this.t;
    const openList = t.priorityQueue('open');
    const moves = new Map<number, number>([[encode(start), 0]]); // the fewest moves known to reach each board
    const parent = new Map<number, number>([[encode(start), -1]]);
    const closed = new Set<number>();
    openList.push(encode(start), this.estimate(start));
    let expanded = 0;
    const goal = encode(GOAL);
    while (!openList.empty()) {
      const code = openList.pop();
      if (closed.has(code)) {
        continue; // an older entry for a board already expanded by a shorter way
      }
      closed.add(code);
      const tiles = decode(code);
      this.show(tiles);
      expanded += 1;
      t.set('moves made', moves.get(code)!);
      t.set('estimate left', this.estimate(tiles));
      t.set('expanded', expanded);
      if (code === goal) {
        break;
      }
      const blank = tiles.indexOf(0);
      for (let k = 0; k < 4; k++) {
        const r = Math.floor(blank / 3) + ROW_STEP[k];
        const c = (blank % 3) + COL_STEP[k];
        if (r < 0 || r > 2 || c < 0 || c > 2) {
          continue;
        }
        const child = [...tiles];
        child[blank] = child[r * 3 + c];
        child[r * 3 + c] = 0;
        const childCode = encode(child);
        if (closed.has(childCode)) {
          continue;
        }
        if (!moves.has(childCode) || moves.get(code)! + 1 < moves.get(childCode)!) {
          moves.set(childCode, moves.get(code)! + 1);
          parent.set(childCode, code);
          openList.push(childCode, moves.get(childCode)! + this.estimate(child));
        }
      }
    }
    const path = [goal];
    while (parent.get(path[path.length - 1]) !== -1) {
      path.push(parent.get(path[path.length - 1])!);
    }
    path.reverse();
    t.note(`Solved in ${path.length - 1} moves after expanding ${expanded} boards. Now the moves from the start`);
    return path;
  }

  /** Show the solution one slide at a time, marking each tile that moves. */
  replay(path: number[]): void {
    this.show(decode(path[0]));
    this.t.set('estimate left', null);
    this.t.set('expanded', null);
    let landed = -1;
    for (let k = 1; k < path.length; k++) {
      if (landed !== -1) {
        this.board.mark(Math.floor(landed / 3), landed % 3, 'idle');
      }
      landed = decode(path[k - 1]).indexOf(0); // the tile slides into where the blank was
      this.t.set('moves made', k);
      this.show(decode(path[k]));
      this.board.mark(Math.floor(landed / 3), landed % 3, 'path');
    }
  }
}

/** Count, on screen, the pairs of tiles out of order when the board is read row by row,
 * marking the tiles that are part of such a pair. Returns the count. */
function showDisorder(board: TracedGrid, tiles: number[], t: Tracer): number {
  let pairs = 0;
  t.set('pairs out of order', pairs);
  const involved = new Array<boolean>(9).fill(false);
  for (let i = 0; i < 9; i++) {
    if (tiles[i] === 0) {
      continue;
    }
    board.mark(Math.floor(i / 3), i % 3, 'active');
    for (let j = i + 1; j < 9; j++) {
      if (tiles[j] !== 0 && tiles[i] > tiles[j]) {
        pairs += 1;
        t.set('pairs out of order', pairs);
        involved[i] = involved[j] = true;
        board.mark(Math.floor(j / 3), j % 3, 'rejected');
      }
    }
    board.mark(Math.floor(i / 3), i % 3, involved[i] ? 'rejected' : 'visited');
  }
  return pairs;
}

interface Input {
  board: number[][];
  heuristic: string;
}

export function run(input: Input, t: Tracer): void {
  const tiles = input.board.flat();
  const board = t.grid('board', { values: input.board.map((row) => row.map((tile) => (tile !== 0 ? tile : null))) });
  if (!solvable(tiles)) {
    const pairs = showDisorder(board, tiles, t);
    const counted = pairs === 1 ? '1 pair of tiles is' : `${pairs} pairs of tiles are`;
    t.note(`${counted} out of order, an odd number. Every slide keeps that number odd or even, and the goal has none: no solution`);
    return;
  }
  const puzzle = new EightPuzzle(board, input.heuristic, t);
  const path = puzzle.search(tiles);
  puzzle.replay(path);
}
