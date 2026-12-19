// A sparse table: the minimum of every block whose length is a power of two, so that the minimum of any range is one comparison of two overlapping blocks.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

/**
 * Range-minimum queries over a fixed array of integers, each answered in O(1).
 *
 * sparse[k][i] is the minimum of the 2^k values that start at i: values[i .. i + 2^k - 1].
 * log[m] is the largest k with 2^k <= m. A range of length m is covered exactly by two
 * blocks of length 2^log[m]: one that starts at its left end and one that ends at its
 * right end. They may overlap, which does not matter for a minimum.
 */
export class SparseTable {
  private readonly t: Tracer;
  private readonly n: number;
  private readonly values: TracedArray;
  private readonly log: TracedArray;
  private readonly levels: number;
  private readonly sparse: TracedGrid;
  private marked: [number, number][] = []; // cells the last query marked

  constructor(t: Tracer, values: readonly number[]) {
    this.t = t;
    this.n = values.length;
    this.values = t.array('values', values);
    this.log = t.array('log', new Array<number>(this.n + 1).fill(0));
    this.levels = this.buildLog();
    const rows: string[] = [];
    for (let k = 0; k < this.levels; k++) {
      rows.push(`len ${2 ** k}`);
    }
    const cols: string[] = [];
    for (let i = 0; i < this.n; i++) {
      cols.push(String(i));
    }
    this.sparse = t.table('sparse', rows, cols);
    t.legend('path', 'Block used');
    this.buildTable();
  }

  /**
   * log[1] = 0, and halving a length takes one off its logarithm: log[m] = log[m / 2] + 1.
   *
   * Returns the number of rows the table needs: one for each block length 1, 2, 4, ... up to n.
   */
  private buildLog(): number {
    this.log.mark(0, 'rejected'); // no range has length 0
    this.t.note('The log table: log[m] is the largest k with 2^k <= m');
    for (let m = 2; m <= this.n; m++) {
      const half = this.log.get(Math.floor(m / 2));
      this.log.set(m, half + 1);
    }
    return this.log.peek(this.n) + 1;
  }

  /** Row 0 is the values. Each block of row k is two neighbouring blocks of row k - 1. */
  private buildTable(): void {
    this.t.note('Row len 1: a block of one value is its own minimum');
    for (let i = 0; i < this.n; i++) {
      this.sparse.set(0, i, this.values.get(i));
    }
    for (let k = 1; k < this.levels; k++) {
      const width = 2 ** k;
      const half = width / 2;
      this.t.note(`Row len ${width}: the smaller of two blocks of length ${half} from the row above`);
      for (let i = 0; i < this.n - width + 1; i++) {
        this.values.range('block', i, i + width - 1);
        const left = this.sparse.get(k - 1, i);
        const right = this.sparse.get(k - 1, i + half);
        this.sparse.set(k, i, Math.min(left, right));
      }
    }
    this.values.range('block', 0, -1);
  }

  /** The minimum of values[lo..hi], both ends included: two table reads, whatever the length. */
  rangeMin(lo: number, hi: number): number {
    this.clearMarks();
    const length = hi - lo + 1;
    this.values.range('query', lo, hi);
    const k = this.log.get(length);
    const width = 2 ** k;
    this.t.note(`Length ${length}: log[${length}] = ${k}, so two blocks of length ${width}, `
      + `one from ${lo} and one ending at ${hi}`);
    this.values.range('left', lo, lo + width - 1);
    this.values.range('right', hi - width + 1, hi);
    const left = this.sparse.get(k, lo);
    this.mark(k, lo);
    const right = this.sparse.get(k, hi - width + 1);
    this.mark(k, hi - width + 1);
    const smallest = Math.min(left, right);
    this.t.set('min', smallest);
    return smallest;
  }

  private mark(k: number, i: number): void {
    this.sparse.mark(k, i, 'path');
    this.marked.push([k, i]);
  }

  /** Remove the marks the previous query left on the table. */
  private clearMarks(): void {
    for (const [k, i] of this.marked) {
      this.sparse.mark(k, i, 'idle');
    }
    this.marked = [];
  }
}

export function run(input: { values: number[]; queries: [number, number][] }, t: Tracer): void {
  const table = new SparseTable(t, input.values);
  for (const [lo, hi] of input.queries) {
    table.rangeMin(lo, hi);
  }
}
