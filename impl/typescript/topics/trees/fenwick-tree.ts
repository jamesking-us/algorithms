// A Fenwick tree (binary indexed tree): prefix sums and point updates in O(log n), in one plain array.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Prefix sums over values[1..n], with point updates. Index 0 is not used.
 *
 * tree[i] holds the sum of a block of values that ends at i. The block is as long as the
 * lowest set bit of i is worth, `i & -i`: tree[6] covers values[5..6], tree[8] covers values[1..8].
 */
export class FenwickTree {
  private readonly t: Tracer;
  private readonly n: number;
  private readonly digits: number;
  private readonly values: TracedArray;
  private readonly tree: TracedArray;
  private marked: number[] = []; // tree cells the last operation marked
  private queryShown = false;

  constructor(t: Tracer, values: readonly number[]) {
    this.t = t;
    this.n = values.length;
    this.digits = this.n.toString(2).length; // binary digits needed to write any index (at least one)
    this.values = t.array('values', [0, ...values]);
    this.tree = t.array('tree', new Array<number>(this.n + 1).fill(0));
    this.values.mark(0, 'rejected');
    this.tree.mark(0, 'rejected');
    this.build();
  }

  /** Start every cell with its own value, then add each finished cell into the next cell that covers it. */
  private build(): void {
    this.t.note('Build: every cell starts with its own value');
    for (let i = 1; i <= this.n; i++) {
      this.tree.set(i, this.values.get(i));
    }
    this.t.note('Then each cell, in order, is added into the next longer block that contains it');
    for (let i = 1; i <= this.n; i++) {
      this.showBlock(i);
      const parent = i + (i & -i);
      if (parent <= this.n) {
        const blockSum = this.tree.get(i);
        this.tree.set(parent, this.tree.get(parent) + blockSum);
      }
    }
  }

  /** The sum of values[1..i]. */
  prefixSum(i: number): number {
    this.clearMarks();
    this.values.range('query', 1, i);
    this.queryShown = true;
    const total = this.prefix(i, 'path');
    this.t.set('sum', total);
    return total;
  }

  /** The sum of values[lo..hi]: the prefix sum up to hi, less the prefix sum up to lo - 1. */
  rangeSum(lo: number, hi: number): number {
    this.clearMarks();
    this.values.range('query', lo, hi);
    this.queryShown = true;
    const upper = this.prefix(hi, 'path');
    const lower = this.prefix(lo - 1, 'rejected');
    this.t.set('sum', `${upper} - ${lower} = ${upper - lower}`);
    return upper - lower;
  }

  /** Add up the blocks that tile values[1..i], from the one ending at i back to the start. */
  private prefix(i: number, state: string): number {
    let total = 0;
    while (i > 0) {
      this.showBlock(i);
      total += this.tree.get(i);
      this.mark(i, state);
      i -= i & -i; // drop the lowest set bit: the block that ends where this one begins
    }
    return total;
  }

  /** Add delta to values[i], and to every tree cell whose block contains i. */
  add(i: number, delta: number): void {
    this.clearMarks();
    if (this.queryShown) {
      this.values.range('query', 0, -1);
      this.queryShown = false;
    }
    this.values.set(i, this.values.get(i) + delta);
    while (i <= this.n) {
      this.showBlock(i);
      this.tree.set(i, this.tree.get(i) + delta);
      this.mark(i, 'active');
      i += i & -i; // add the lowest set bit: the next longer block that contains this one
    }
  }

  /** Show i in binary and the block of values that tree[i] covers. */
  private showBlock(i: number): void {
    const low = i & -i;
    this.t.set('i', `${i} (binary ${binary(i, this.digits)}), lowest set bit ${low}`);
    this.values.range('block', i - low + 1, i);
  }

  private mark(i: number, state: string): void {
    this.tree.mark(i, state);
    this.marked.push(i);
  }

  /** Remove the marks the previous operation left on the tree. */
  private clearMarks(): void {
    for (const i of this.marked) {
      this.tree.mark(i, 'idle');
    }
    this.marked = [];
  }

  /** The values, without the unused slot 0, untraced. */
  toArray(): number[] {
    return this.values.toArray().slice(1);
  }
}

/** i written in binary, with leading zeros up to `digits` digits. */
function binary(i: number, digits: number): string {
  return i.toString(2).padStart(digits, '0');
}

type Operation = [string, ...number[]];

function apply(tree: FenwickTree, operation: Operation): void {
  const name = operation[0];
  if (name === 'prefix_sum') {
    tree.prefixSum(operation[1]);
  } else if (name === 'range_sum') {
    tree.rangeSum(operation[1], operation[2]);
  } else if (name === 'add') {
    tree.add(operation[1], operation[2]);
  }
}

export function run(input: { values: number[]; operations: Operation[] }, t: Tracer): void {
  const tree = new FenwickTree(t, input.values);
  for (const operation of input.operations) {
    apply(tree, operation);
  }
}
