// A Count-Min sketch: a small table of counters that says how often each item of a stream
// has occurred, never too low and seldom much too high, without storing the items.
import type { TracedGrid, Tracer } from '#algoviz';

const PRIME = 2147483647n; // 2^31 - 1
// Row r hashes with ((A[r] * code + B[r]) mod PRIME) mod columns: a different function for each row.
// The product needs up to 61 bits, more than a number holds exactly, so it is computed as a bigint.
const A = [742938285n, 950706376n, 1226874159n, 62089911n];
const B = [11n, 23n, 37n, 59n];

/** A number computed from every letter of the word, in order. */
export function codeOf(word: string): number {
  let h = 0;
  for (const letter of word) {
    h = (h * 31 + letter.codePointAt(0)!) & 0x7fffffff; // keep 31 bits: the same in every language
  }
  return h;
}

/** Counts of the items of a stream, in `rows` rows of `columns` counters. At most four rows. */
export class CountMinSketch {
  private readonly t: Tracer;
  private readonly rows: number;
  private readonly columns: number;
  private readonly counters: TracedGrid;
  private touched: number[] = []; // the columns marked for the last item, one in each row

  constructor(t: Tracer, rows: number, columns: number) {
    this.t = t;
    this.rows = rows;
    this.columns = columns;
    const rowNames = Array.from({ length: rows }, (_, row) => `h${row + 1}`);
    const columnNames = Array.from({ length: columns }, (_, column) => String(column));
    this.counters = t.table('counters', rowNames, columnNames); // an empty cell is a counter at zero
  }

  /** The hash function of a row: which of the row's counters belongs to the word. */
  column(row: number, word: string): number {
    return Number((A[row] * BigInt(codeOf(word)) + B[row]) % PRIME) % this.columns;
  }

  /** Hash the word once for each row and mark its counter in every row. */
  private locate(word: string): number[] {
    for (let row = 0; row < this.touched.length; row++) {
      this.counters.mark(row, this.touched[row], 'idle');
    }
    this.touched = Array.from({ length: this.rows }, (_, row) => this.column(row, word));
    const listed = this.touched.map((column) => String(column)).join(', ');
    this.t.set('hash', `${word}: columns ${listed}`);
    for (let row = 0; row < this.rows; row++) {
      this.counters.mark(row, this.touched[row], 'active');
    }
    return this.touched;
  }

  /** Count one more occurrence of the word: add one to its counter in every row. */
  add(word: string): void {
    const columns = this.locate(word);
    for (let row = 0; row < this.rows; row++) {
      this.counters.set(row, columns[row], this.counters.value(row, columns[row]) + 1);
    }
  }

  /** How often the word was added: the smallest of its counters. Never less than the truth. */
  estimate(word: string): number {
    const columns = this.locate(word);
    let smallest = this.counters.get(0, columns[0]);
    let seen = String(smallest);
    for (let row = 1; row < this.rows; row++) {
      const count = this.counters.get(row, columns[row]);
      seen += `, ${count}`;
      if (count < smallest) {
        smallest = count;
      }
    }
    this.t.set('estimate', `min(${seen}) = ${smallest}`);
    return smallest;
  }

  /** Every counter, row by row, untraced. */
  toArrays(): number[][] {
    return Array.from({ length: this.rows }, (_, row) =>
      Array.from({ length: this.columns }, (_, column) => this.counters.value(row, column)),
    );
  }
}

export function run(input: { rows: number; columns: number; operations: [string, string][] }, t: Tracer): void {
  const sketch = new CountMinSketch(t, input.rows, input.columns);
  const truth = new Map<string, number>(); // the exact counts, which the sketch exists to avoid storing
  for (const [name, word] of input.operations) {
    if (name === 'add') {
      sketch.add(word);
      truth.set(word, (truth.get(word) ?? 0) + 1);
    } else if (name === 'estimate') {
      const estimate = sketch.estimate(word);
      const count = truth.get(word) ?? 0;
      if (estimate === count) {
        t.note(`${word}: the estimate is ${estimate} and the true count is ${count}: exact`);
      } else {
        t.note(`${word}: the estimate is ${estimate} and the true count is ${count}: ${estimate - count} too high`);
      }
    }
  }
}
