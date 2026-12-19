// Square-root decomposition: cut an array into blocks of about sqrt(n) values and keep each block's sum, so that a range sum reads O(sqrt n) numbers.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Range sums with point updates over blocks of `size` values.
 *
 * Block k covers values[k * size .. (k + 1) * size - 1] (the last block may be shorter) and
 * blocks[k] is their sum. `size` is the smallest number whose square is at least n.
 */
export class SqrtDecomposition {
  private readonly t: Tracer;
  private readonly n: number;
  private readonly size: number;
  private readonly count: number;
  private readonly values: TracedArray;
  private readonly blocks: TracedArray;
  private marked: number[] = []; // blocks the last operation marked

  constructor(t: Tracer, values: readonly number[]) {
    this.t = t;
    this.n = values.length;
    let size = 1;
    while (size * size < this.n) {
      size += 1;
    }
    this.size = size;
    this.count = Math.floor((this.n + this.size - 1) / this.size);
    this.values = t.array('values', values);
    this.blocks = t.array('blocks', new Array<number>(this.count).fill(0));
    this.t.set('block size', this.size);
    this.build();
  }

  /** Each block's sum, one block at a time. */
  private build(): void {
    this.t.note(`Cut ${this.n} values into blocks of ${this.size}, and add up each block`);
    for (let k = 0; k < this.count; k++) {
      const [lo, hi] = this.block(k);
      this.values.range('block', lo, hi);
      let total = 0;
      for (let i = lo; i <= hi; i++) {
        total += this.values.get(i);
      }
      this.blocks.set(k, total);
    }
    this.values.range('block', 0, -1);
  }

  /** The first and last positions of block k. */
  private block(k: number): [number, number] {
    return [k * this.size, Math.min((k + 1) * this.size, this.n) - 1];
  }

  /** The sum of values[lo..hi], both ends included. */
  rangeSum(lo: number, hi: number): number {
    this.clearMarks();
    this.values.range('query', lo, hi);
    const first = Math.floor(lo / this.size);
    const last = Math.floor(hi / this.size);
    let total = 0;
    if (first === last) {
      this.t.note('Both ends are in one block: add up the values one by one');
      total += this.addValues(first, lo, hi);
    } else {
      total += this.addValues(first, lo, this.block(first)[1]);
      for (let k = first + 1; k < last; k++) {
        this.mark(k, 'path'); // a whole block inside the query: its sum is used as it is
        const [loK, hiK] = this.block(k);
        this.values.range('block', loK, hiK);
        total += this.blocks.get(k);
      }
      total += this.addValues(last, this.block(last)[0], hi);
    }
    this.values.range('block', 0, -1);
    this.t.set('sum', total);
    return total;
  }

  /** Part of block k is in the query: add up just those values. */
  private addValues(k: number, lo: number, hi: number): number {
    this.mark(k, 'active');
    this.values.range('block', lo, hi);
    let total = 0;
    for (let i = lo; i <= hi; i++) {
      total += this.values.get(i);
    }
    return total;
  }

  /** Set values[index]: its block's sum changes by the difference. */
  update(index: number, value: number): void {
    this.clearMarks();
    this.values.range('query', 0, -1);
    const old = this.values.get(index);
    this.values.set(index, value);
    const k = Math.floor(index / this.size);
    this.mark(k, 'active');
    const blockSum = this.blocks.get(k);
    this.blocks.set(k, blockSum + value - old);
  }

  private mark(k: number, state: string): void {
    this.blocks.mark(k, state);
    this.marked.push(k);
  }

  private clearMarks(): void {
    for (const k of this.marked) {
      this.blocks.mark(k, 'idle');
    }
    this.marked = [];
  }

  /** The values, untraced. */
  toArray(): number[] {
    return this.values.toArray();
  }
}

type Operation = [string, ...number[]];

function apply(blocks: SqrtDecomposition, operation: Operation): void {
  const name = operation[0];
  if (name === 'range_sum') {
    blocks.rangeSum(operation[1], operation[2]);
  } else if (name === 'update') {
    blocks.update(operation[1], operation[2]);
  }
}

export function run(input: { values: number[]; operations: Operation[] }, t: Tracer): void {
  const blocks = new SqrtDecomposition(t, input.values);
  for (const operation of input.operations) {
    apply(blocks, operation);
  }
}
