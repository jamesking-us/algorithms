// A wavelet tree: one bit per value per level says which half of the alphabet the value is in, and counting bits answers rank and k-th smallest queries on any range in O(log sigma).
import type { TracedGrid, Tracer } from '#algoviz';

/** 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st. */
function ordinal(k: number): string {
  if (k % 100 >= 11 && k % 100 <= 13) {
    return `${k}th`;
  }
  const suffixes: Record<number, string> = { 1: 'st', 2: 'nd', 3: 'rd' };
  return String(k) + (suffixes[k % 10] ?? 'th');
}

/**
 * A wavelet tree over values in 0..sigma-1, sigma a power of two, stored level by level.
 *
 * Level 0 is the sequence. A node splits its values by one bit, the most significant first:
 * bit 0 sends a value to the left child, bit 1 to the right, keeping their order. Laid out
 * level by level, every node is a contiguous stretch of its level, with the left child's
 * values first. Row "bits d" holds each value's bit at level d, and "ones d" counts the ones
 * in "bits d" before each position, so that the ones in any stretch take two reads.
 */
export class WaveletTree {
  private readonly t: Tracer;
  private readonly n: number;
  private readonly levels: number;
  private readonly table: TracedGrid;
  private marked: [number, number][] = []; // cells the last query marked

  constructor(t: Tracer, sigma: number, values: readonly number[]) {
    this.t = t;
    this.n = values.length;
    let levels = 0;
    while (2 ** levels < sigma) {
      levels += 1;
    }
    this.levels = levels;
    const rows: string[] = [];
    for (let d = 0; d < this.levels; d++) {
      rows.push(`level ${d}`, `bits ${d}`, `ones ${d}`);
    }
    rows.push(`level ${this.levels}`);
    const cols: string[] = [];
    for (let i = 0; i <= this.n; i++) {
      cols.push(String(i));
    }
    this.table = t.table('levels', rows, cols);
    this.build(values);
  }

  private level(d: number): number {
    return 3 * d;
  }

  private bits(d: number): number {
    return 3 * d + 1;
  }

  private ones(d: number): number {
    return 3 * d + 2;
  }

  private build(values: readonly number[]): void {
    this.t.note('Level 0 is the sequence itself');
    for (let i = 0; i < this.n; i++) {
      this.table.set(this.level(0), i, values[i]);
    }
    let nodes: [number, number][] = [[0, this.n]];
    for (let d = 0; d < this.levels; d++) {
      const shift = this.levels - 1 - d;
      this.t.note(`Level ${d}: bit ${shift} of each value; 0 goes left, 1 goes right`);
      this.table.set(this.ones(d), 0, 0);
      let ones = 0;
      for (let i = 0; i < this.n; i++) {
        const value = this.table.get(this.level(d), i);
        const bit = (value >> shift) & 1;
        this.table.set(this.bits(d), i, bit);
        ones += bit;
        this.table.set(this.ones(d), i + 1, ones);
      }
      // Each node passes its 0s, then its 1s, to the next level, each group in its order.
      const children: [number, number][] = [];
      for (const [start, end] of nodes) {
        let at = start;
        for (const want of [0, 1]) {
          const first = at;
          for (let i = start; i < end; i++) {
            if (this.table.value(this.bits(d), i) === want) {
              this.table.set(this.level(d + 1), at, this.table.value(this.level(d), i));
              at += 1;
            }
          }
          children.push([first, at]);
        }
      }
      nodes = children;
    }
    this.t.note(`Level ${this.levels} holds the values in sorted order`);
  }

  /** The k-th smallest (k from 1) of values[lo..hi]: go left if the range has at least k zeros. */
  kthSmallest(lo: number, hi: number, k: number): number {
    this.clearMarks();
    this.t.note(`The ${ordinal(k)} smallest of positions ${lo} to ${hi}`);
    let l = lo; // the range, as positions start <= l <= r <= end in the current node
    let r = hi + 1;
    let start = 0;
    let end = this.n;
    let value = 0;
    for (let d = 0; d < this.levels; d++) {
      this.markRange(d, l, r);
      const onesStart = this.table.get(this.ones(d), start);
      const onesL = this.table.get(this.ones(d), l);
      const onesR = this.table.get(this.ones(d), r);
      const onesEnd = this.table.get(this.ones(d), end);
      const zerosHere = (r - l) - (onesR - onesL);
      const zerosNode = (end - start) - (onesEnd - onesStart);
      if (k <= zerosHere) {
        this.t.note(`Level ${d}: ${zerosHere} of the range have bit 0, and k = ${k} ≤ ${zerosHere}: go left`);
        l = start + (l - start) - (onesL - onesStart); // zeros before l in the node
        r = l + zerosHere;
        end = start + zerosNode;
      } else {
        this.t.note(`Level ${d}: ${zerosHere} of the range have bit 0, and k = ${k} > ${zerosHere}: `
          + 'skip them and go right');
        k -= zerosHere; // the zeros are all smaller
        l = start + zerosNode + (onesL - onesStart); // ones before l in the node
        r = l + (onesR - onesL);
        start += zerosNode;
        value |= 1 << (this.levels - 1 - d);
      }
      this.t.set('k', k);
    }
    this.markRange(this.levels, l, r, 'path');
    this.t.set('answer', value);
    return value;
  }

  /** How many times c occurs in values[lo..hi]: follow c's bits down, keeping the part of the range that matches. */
  rank(c: number, lo: number, hi: number): number {
    this.clearMarks();
    this.t.note(`How many ${c}s in positions ${lo} to ${hi}`);
    let l = lo;
    let r = hi + 1;
    let start = 0;
    let end = this.n;
    for (let d = 0; d < this.levels; d++) {
      this.markRange(d, l, r);
      const bit = (c >> (this.levels - 1 - d)) & 1;
      const onesStart = this.table.get(this.ones(d), start);
      const onesL = this.table.get(this.ones(d), l);
      const onesR = this.table.get(this.ones(d), r);
      const onesEnd = this.table.get(this.ones(d), end);
      const zerosNode = (end - start) - (onesEnd - onesStart);
      this.t.note(`Bit ${this.levels - 1 - d} of ${c} is ${bit}: keep the part of the range with bit ${bit}`);
      if (bit === 0) {
        l = start + (l - start) - (onesL - onesStart);
        r = start + (r - start) - (onesR - onesStart);
        end = start + zerosNode;
      } else {
        l = start + zerosNode + (onesL - onesStart);
        r = start + zerosNode + (onesR - onesStart);
        start += zerosNode;
      }
      this.t.set('count', r - l);
    }
    this.markRange(this.levels, l, r, 'path');
    this.t.set('answer', r - l);
    return r - l;
  }

  /** Mark positions l..r-1 of level d: where the query's values are at this level. */
  private markRange(d: number, l: number, r: number, state: string = 'active'): void {
    for (let i = l; i < r; i++) {
      this.table.mark(this.level(d), i, state);
      this.marked.push([this.level(d), i]);
    }
  }

  private clearMarks(): void {
    for (const [row, col] of this.marked) {
      this.table.mark(row, col, 'idle');
    }
    this.marked = [];
  }
}

type Operation = [string, ...number[]];

function apply(tree: WaveletTree, operation: Operation): void {
  const name = operation[0];
  if (name === 'kth_smallest') {
    tree.kthSmallest(operation[1], operation[2], operation[3]);
  } else if (name === 'rank') {
    tree.rank(operation[1], operation[2], operation[3]);
  }
}

export function run(input: { sigma: number; values: number[]; operations: Operation[] }, t: Tracer): void {
  const tree = new WaveletTree(t, input.sigma, input.values);
  for (const operation of input.operations) {
    apply(tree, operation);
  }
}
