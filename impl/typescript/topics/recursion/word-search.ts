// Word search: find a word in a grid of letters along a path of neighbouring cells, using no cell twice.
//
// Depth-first search with backtracking: mark a cell while it is on the path, unmark it on the way back.
import type { TracedText, Tracer } from '#algoviz';

// Up, right, down, left: the order every grid in this project uses.
const STEPS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1]];

class WordSearch {
  rows: TracedText[]; // rows[r] is row r of the grid, one letter per cell
  word: TracedText;
  t: Tracer;
  onPath: boolean[][];
  path: [number, number][] = [];

  constructor(rows: TracedText[], word: TracedText, t: Tracer) {
    this.rows = rows;
    this.word = word;
    this.t = t;
    this.onPath = rows.map(() => new Array<boolean>(rows[0].size()).fill(false));
  }

  /** Try every cell as the start. Return the cells of the first path that spells the word, or []. */
  find(): [number, number][] {
    for (let r = 0; r < this.rows.length; r++) {
      for (let c = 0; c < this.rows[r].size(); c++) {
        if (this.search(r, c, 0)) {
          return this.path;
        }
      }
    }
    return [];
  }

  /** Can the path go on from cell (r, c) and spell word[i:]? */
  search(r: number, c: number, i: number): boolean {
    if (!this.rows[r].equal(c, this.word, i)) {
      return false;
    }
    this.t.enter('search', { row: r, col: c, i });
    this.onPath[r][c] = true; // mark: this cell is in use
    this.path.push([r, c]);
    this.rows[r].mark(c, 'path');
    this.word.mark(i, 'path');
    if (i + 1 === this.word.size()) {
      this.t.exit();
      return true;
    }
    for (const [dr, dc] of STEPS) {
      const nr = r + dr;
      const nc = c + dc;
      if (0 <= nr && nr < this.rows.length && 0 <= nc && nc < this.rows[nr].size() && !this.onPath[nr][nc]) {
        if (this.search(nr, nc, i + 1)) {
          this.t.exit();
          return true;
        }
      }
    }
    this.onPath[r][c] = false; // unmark: a different path may use this cell
    this.path.pop();
    this.rows[r].mark(c, 'idle');
    this.word.mark(i, 'idle');
    this.t.exit();
    return false;
  }
}

interface Input {
  grid: string[];
  word: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'On the path');
  const grid = input.grid;
  const rows = grid.map((line, r) => t.text(`row ${r}`, line));
  for (let r = 1; r < rows.length; r++) {
    rows[r].align(rows[0], 0); // draw the rows one under another, as a grid
  }
  const word = t.text('word', input.word);
  const path = new WordSearch(rows, word, t).find();
  if (path.length === 0) {
    t.note(`No path of neighbouring cells spells ${input.word}`);
  }
}
