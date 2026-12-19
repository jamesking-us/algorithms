// Dancing links: Knuth's Algorithm X for exact cover, on a sparse table of doubly linked nodes.
//
// Each 1 in the table is a node linked to its neighbours left, right, up and down. Covering an item
// unlinks the options that contain it; uncovering puts the same nodes back in reverse order, which
// works because a removed node still remembers its neighbours.
import type { TracedGrid, Tracer } from '#algoviz';

/**
 * Finds every set of options (rows) that together contain each item (column) exactly once.
 *
 * Node 0 is the root, nodes 1..m head the item columns, and the rest are the 1s of the table.
 * The sizes table above the options shows how many options are still linked into each column.
 */
class DancingLinks {
  private readonly options: TracedGrid;
  private readonly sizes: TracedGrid;
  private readonly t: Tracer;
  private readonly names: string[]; // what each option is called
  private readonly left: number[] = [];
  private readonly right: number[] = [];
  private readonly up: number[] = [];
  private readonly down: number[] = [];
  private readonly column: number[] = []; // the header of the node's column
  private readonly row: number[] = []; // the option the node belongs to (-1 for the root and headers)
  private readonly size: number[]; // how many options are still linked into each column
  private readonly chosen: number[] = []; // the options picked so far
  readonly solutions: number[][] = [];

  constructor(options: TracedGrid, sizes: TracedGrid, t: Tracer, names: string[]) {
    this.options = options;
    this.sizes = sizes;
    this.t = t;
    this.names = names;
    const items = options.cols();
    this.size = new Array<number>(items + 1).fill(0);
    for (let c = 0; c < items + 1; c++) {
      // The root and the headers form one circular row; each header starts as an empty column.
      this.addNode(c, -1);
      this.left[c] = c > 0 ? c - 1 : items;
      this.right[c] = c < items ? c + 1 : 0;
    }
    for (let r = 0; r < options.rows(); r++) {
      let first = -1; // the option's first node
      for (let item = 0; item < items; item++) {
        if (options.value(r, item) === 0) {
          continue;
        }
        const c = item + 1;
        const node = this.addNode(c, r);
        if (first < 0) {
          first = node;
        } else {
          // Append the node at the end of its option's circular row ...
          this.left[node] = this.left[first];
          this.right[node] = first;
          this.right[this.left[first]] = node;
          this.left[first] = node;
        }
        // ... and at the bottom of its column.
        this.up[node] = this.up[c];
        this.down[node] = c;
        this.down[this.up[c]] = node;
        this.up[c] = node;
        this.size[c] += 1;
      }
    }
    for (let c = 1; c < items + 1; c++) {
      sizes.set(0, c - 1, this.size[c]);
    }
  }

  /** A new node in this column and option, linked only to itself in all four directions. */
  addNode(column: number, row: number): number {
    const node = this.left.length;
    this.left.push(node);
    this.right.push(node);
    this.up.push(node);
    this.down.push(node);
    this.column.push(column);
    this.row.push(row);
    return node;
  }

  /** Take node j out of its column. It keeps its own up and down links. */
  unlink(j: number): void {
    this.down[this.up[j]] = this.down[j];
    this.up[this.down[j]] = this.up[j];
    const c = this.column[j];
    this.size[c] -= 1;
    this.options.mark(this.row[j], c - 1, 'rejected');
    this.sizes.set(0, c - 1, this.size[c]);
  }

  /** Put node j back where it was, using the links it kept. */
  relink(j: number): void {
    const c = this.column[j];
    this.size[c] += 1;
    this.sizes.set(0, c - 1, this.size[c]);
    this.options.mark(this.row[j], c - 1, 'idle');
    this.down[this.up[j]] = j;
    this.up[this.down[j]] = j;
  }

  /** Remove column c from the header row, and every option that contains c from the other columns. */
  cover(c: number): void {
    this.sizes.mark(0, c - 1, 'rejected');
    this.right[this.left[c]] = this.right[c];
    this.left[this.right[c]] = this.left[c];
    let i = this.down[c];
    while (i !== c) {
      this.options.mark(this.row[i], c - 1, 'rejected');
      let j = this.right[i];
      while (j !== i) {
        this.unlink(j);
        j = this.right[j];
      }
      i = this.down[i];
    }
  }

  /** Undo cover(c), visiting the nodes in exactly the opposite order. */
  uncover(c: number): void {
    let i = this.up[c];
    while (i !== c) {
      let j = this.left[i];
      while (j !== i) {
        this.relink(j);
        j = this.left[j];
      }
      this.options.mark(this.row[i], c - 1, 'idle');
      i = this.up[i];
    }
    this.right[this.left[c]] = c;
    this.left[this.right[c]] = c;
    this.sizes.mark(0, c - 1, 'idle');
  }

  /** Mark every cell of the option that node r belongs to. */
  markOption(r: number, state: string): void {
    let j = r;
    for (;;) {
      this.options.mark(this.row[j], this.column[j] - 1, state);
      j = this.right[j];
      if (j === r) {
        break;
      }
    }
  }

  /** Algorithm X: cover the item with the fewest options left, then try each of those options in turn. */
  search(): void {
    this.t.enter('search', { depth: this.chosen.length });
    if (this.right[0] === 0) {
      // Every item is covered: the chosen options are an exact cover.
      const cover = [...this.chosen].sort((a, b) => a - b);
      this.solutions.push(cover);
      this.t.set('solutions', this.solutions.length);
      this.t.set('cover', cover.map((r) => this.names[r]).join(', '));
      this.t.exit();
      return;
    }
    // Choose the column with the fewest options left: the leftmost of them on a tie.
    let best = 0;
    let fewest = 0;
    let c = this.right[0];
    while (c !== 0) {
      const count = this.sizes.get(0, c - 1);
      if (best === 0 || count < fewest) {
        best = c;
        fewest = count;
      }
      c = this.right[c];
    }
    if (fewest === 0) {
      // No option left contains this item, so nothing below here can cover it.
      this.sizes.mark(0, best - 1, 'active');
      this.sizes.mark(0, best - 1, 'idle');
      this.t.exit();
      return;
    }
    this.cover(best);
    let r = this.down[best];
    while (r !== best) {
      this.chosen.push(this.row[r]);
      this.markOption(r, 'path');
      let j = this.right[r];
      while (j !== r) {
        this.cover(this.column[j]);
        j = this.right[j];
      }
      this.search();
      j = this.left[r];
      while (j !== r) {
        this.uncover(this.column[j]);
        j = this.left[j];
      }
      this.markOption(r, 'rejected'); // still out of play while column `best` is covered
      this.chosen.pop();
      r = this.down[r];
    }
    this.uncover(best);
    this.t.exit();
  }
}

/** Return every exact cover of the options table, each as a sorted list of row numbers. */
export function exactCovers(t: Tracer, options: TracedGrid, sizes: TracedGrid, names: string[]): number[][] {
  const links = new DancingLinks(options, sizes, t, names);
  links.search();
  if (links.solutions.length === 0) {
    t.note('Every branch ended at an item that no option left could cover: there is no exact cover');
  }
  return links.solutions;
}

interface Input {
  options: { values: number[][]; row_labels: string[]; col_labels: string[] };
}

export function run(input: Input, t: Tracer): void {
  const sizes = t.table('sizes', ['size'], input.options.col_labels);
  const options = t.grid('options', input.options);
  t.legend('path', 'Chosen');
  t.legend('rejected', 'Covered');
  t.legend('active', 'No option left');
  exactCovers(t, options, sizes, input.options.row_labels);
}
