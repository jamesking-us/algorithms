// Bitset: a set of small integers kept as the bits of a few machine words. Adding, removing and
// testing touch one bit; union, intersection and difference combine a whole word at a time.
import type { TracedGrid, Tracer } from '#algoviz';

const WORD = 8; // bits per word: 64 on a real machine, 8 here so that every bit fits on screen
const VALUE = WORD; // the table's last column holds each word as a number

/**
 * Three sets of the integers 0 to universe-1: A, B and C, the result of combining A and B.
 *
 * Each set is `words` rows of the table, one per word. Element x lives in word x / WORD, at bit
 * x % WORD; the row shows the word's bits, the highest on the left, and then the word as a number.
 */
export class Bitsets {
  static readonly NAMES = ['A', 'B', 'C'];

  private readonly t: Tracer;
  readonly words: number;
  private readonly table: TracedGrid;
  private marked: [number, number][] = [];

  constructor(t: Tracer, universe: number, a: number[], b: number[]) {
    this.t = t;
    this.words = Math.floor((universe + WORD - 1) / WORD);
    // The starting words, worked out before the table is drawn.
    const words = new Array<number>(3 * this.words).fill(0);
    [a, b].forEach((members, s) => {
      for (const x of members) {
        words[this.row(s, Math.floor(x / WORD))] |= 1 << (x % WORD);
      }
    });
    const values: (number | null)[][] = [];
    for (const word of words) {
      const bits: (number | null)[] = [];
      for (let bit = WORD - 1; bit >= 0; bit--) {
        bits.push(((word >> bit) & 1) !== 0 ? 1 : null);
      }
      values.push([...bits, word]);
    }
    const rows: string[] = [];
    for (const name of Bitsets.NAMES) {
      for (let w = 0; w < this.words; w++) {
        rows.push(`${name} word ${w}`);
      }
    }
    const columns: string[] = [];
    for (let bit = WORD - 1; bit >= 0; bit--) {
      columns.push(String(bit));
    }
    columns.push('value');
    this.table = this.t.grid('bits', { values, row_labels: rows, col_labels: columns });
  }

  private row(s: number, w: number): number {
    return s * this.words + w;
  }

  private column(bit: number): number {
    return WORD - 1 - bit;
  }

  /** Write a word back, and show each bit that changed. */
  private store(row: number, word: number): void {
    const old = this.table.value(row, VALUE);
    this.table.set(row, VALUE, word);
    for (let bit = 0; bit < WORD; bit++) {
      const mask = 1 << bit;
      if ((old & mask) !== (word & mask)) {
        if ((word & mask) !== 0) {
          this.table.set(row, this.column(bit), 1);
        } else {
          this.table.clear(row, this.column(bit));
        }
      }
    }
  }

  private mark(row: number, bit: number, state: string): void {
    this.table.mark(row, this.column(bit), state);
    this.marked.push([row, this.column(bit)]);
  }

  clearMarks(): void {
    for (const [row, column] of this.marked) {
      this.table.mark(row, column, 'idle');
    }
    this.marked = [];
  }

  /** Set bit x % WORD of word x / WORD. */
  add(s: number, x: number): void {
    const row = this.row(s, Math.floor(x / WORD));
    const word = this.table.get(row, VALUE);
    this.store(row, word | (1 << (x % WORD)));
    this.mark(row, x % WORD, 'active');
  }

  /** Clear bit x % WORD of word x / WORD: AND with a mask that has every other bit set. */
  remove(s: number, x: number): void {
    const row = this.row(s, Math.floor(x / WORD));
    const word = this.table.get(row, VALUE);
    this.store(row, word & ~(1 << (x % WORD)));
    this.mark(row, x % WORD, 'active');
  }

  /** Test bit x % WORD of word x / WORD. */
  contains(s: number, x: number): boolean {
    const row = this.row(s, Math.floor(x / WORD));
    const word = this.table.get(row, VALUE);
    const found = ((word >> (x % WORD)) & 1) === 1;
    this.mark(row, x % WORD, found ? 'path' : 'rejected');
    return found;
  }

  /** C = A | B, A & B or A & ~B, one word at a time: a single instruction covers WORD elements. */
  combine(operation: string): void {
    for (let w = 0; w < this.words; w++) {
      const a = this.table.get(this.row(0, w), VALUE);
      const b = this.table.get(this.row(1, w), VALUE);
      let word: number;
      if (operation === 'union') {
        word = a | b;
      } else if (operation === 'intersection') {
        word = a & b;
      } else {
        word = a & ~b;
      }
      this.store(this.row(2, w), word);
    }
  }

  /** The number of elements: in each word, clear the lowest set bit until none is left. */
  count(s: number): number {
    let total = 0;
    for (let w = 0; w < this.words; w++) {
      const row = this.row(s, w);
      let word = this.table.get(row, VALUE);
      while (word !== 0) {
        const bit = 31 - Math.clz32(word & -word); // the number of zeros below the lowest set bit
        this.mark(row, bit, 'done');
        word &= word - 1; // subtracting 1 turns the lowest set bit off and the zeros below it on
        total += 1;
        this.t.set('count', total);
      }
    }
    return total;
  }

  /** The elements of a set in increasing order, untraced. */
  members(s: number): number[] {
    const result: number[] = [];
    for (let w = 0; w < this.words; w++) {
      const word = this.table.value(this.row(s, w), VALUE);
      for (let bit = 0; bit < WORD; bit++) {
        if (((word >> bit) & 1) !== 0) {
          result.push(w * WORD + bit);
        }
      }
    }
    return result;
  }
}

const SYMBOLS: Record<string, string> = { union: 'A | B', intersection: 'A & B', difference: 'A & ~B' };

interface Input {
  universe: number;
  a: number[];
  b: number[];
  operations: [string, ...(string | number)[]][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Changed');
  t.legend('path', 'Present');
  t.legend('rejected', 'Absent');
  t.legend('done', 'Counted');
  const sets = new Bitsets(t, input.universe, input.a, input.b);
  for (const operation of input.operations) {
    sets.clearMarks();
    const name = operation[0];
    if (name === 'union' || name === 'intersection' || name === 'difference') {
      const symbol = SYMBOLS[name];
      t.note(`C = ${symbol}: ${sets.words} word operations`);
      sets.combine(name);
      continue;
    }
    const setName = operation[1] as string;
    const s = Bitsets.NAMES.indexOf(setName);
    if (name === 'add') {
      sets.add(s, operation[2] as number);
    } else if (name === 'remove') {
      sets.remove(s, operation[2] as number);
    } else if (name === 'contains') {
      const found = sets.contains(s, operation[2] as number);
      t.note(`${operation[2]} is ${found ? '' : 'not '}in ${setName}`);
    } else {
      const total = sets.count(s);
      t.note(`${setName} has ${total} elements`);
    }
  }
}
