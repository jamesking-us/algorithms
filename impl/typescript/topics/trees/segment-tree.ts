// A segment tree: the sums of a hierarchy of ranges, so that any range can be summed, or a value changed, in O(log n).
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Range sums over an array of integers, with point updates.
 *
 * The tree is stored in an array: the root is tree[0] and the children of tree[i] are
 * tree[2i+1] and tree[2i+2]. The last `leaves` cells are the leaves, and leaf k is values[k].
 */
export class SegmentTree {
  private readonly t: Tracer;
  private readonly n: number;
  private readonly leaves: number;
  private readonly tree: TracedArray;
  private readonly values: TracedArray;
  private marked: number[] = []; // tree nodes the last operation marked
  private queryShown = false;

  constructor(t: Tracer, values: readonly number[]) {
    this.t = t;
    this.n = values.length;
    let leaves = 1;
    while (leaves < this.n) {
      leaves *= 2; // a power of two, so that all the leaves are on the bottom level
    }
    this.leaves = leaves;
    this.tree = t.array('tree', new Array<number>(2 * this.leaves - 1).fill(0), 'heap');
    this.values = t.array('values', values);
    this.build();
  }

  /** Copy the values into the leaves, then give every parent the sum of its two children. */
  private build(): void {
    this.t.note('Build: copy the values into the leaves');
    const firstLeaf = this.leaves - 1;
    for (let k = 0; k < this.n; k++) {
      this.tree.set(firstLeaf + k, this.values.get(k));
    }
    this.t.note('Then every parent, from the last one back to the root, gets the sum of its two children');
    for (let node = firstLeaf - 1; node >= 0; node--) {
      const left = this.tree.get(2 * node + 1);
      const right = this.tree.get(2 * node + 2);
      this.tree.set(node, left + right);
    }
  }

  /** The sum of values[lo..hi], both ends included. */
  rangeSum(lo: number, hi: number): number {
    this.clearMarks();
    this.values.range('query', lo, hi);
    this.queryShown = true;
    const total = this.sum(0, 0, this.leaves - 1, lo, hi);
    this.t.set('sum', total);
    return total;
  }

  /** The sum of the part of values[lo..hi] that lies under a node. The node stands for values[nodeLo..nodeHi]. */
  private sum(node: number, nodeLo: number, nodeHi: number, lo: number, hi: number): number {
    this.showSpan(nodeLo, nodeHi);
    if (hi < nodeLo || nodeHi < lo) {
      this.mark(node, 'rejected'); // no overlap: nothing under this node is wanted
      return 0;
    }
    if (lo <= nodeLo && nodeHi <= hi) {
      this.mark(node, 'path'); // entirely inside the query: its sum is used whole
      return this.tree.get(node);
    }
    this.mark(node, 'active'); // partly inside: ask both children
    const mid = Math.floor((nodeLo + nodeHi) / 2);
    const left = this.sum(2 * node + 1, nodeLo, mid, lo, hi);
    const right = this.sum(2 * node + 2, mid + 1, nodeHi, lo, hi);
    return left + right;
  }

  /** Set values[index] and repair the sums on the path from its leaf up to the root. */
  update(index: number, value: number): void {
    this.clearMarks();
    if (this.queryShown) {
      this.values.range('query', 0, -1);
      this.queryShown = false;
    }
    this.values.set(index, value);
    let node = this.leaves - 1 + index;
    let width = 1; // how many values the node stands for
    this.showSpan(index, index);
    this.mark(node, 'active');
    this.tree.set(node, value);
    while (node > 0) {
      node = Math.floor((node - 1) / 2);
      width *= 2;
      const nodeLo = index - (index % width);
      this.showSpan(nodeLo, nodeLo + width - 1);
      this.mark(node, 'active');
      const left = this.tree.get(2 * node + 1);
      const right = this.tree.get(2 * node + 2);
      this.tree.set(node, left + right);
    }
  }

  /** Show which of the values a tree node stands for. */
  private showSpan(nodeLo: number, nodeHi: number): void {
    this.values.range('node', nodeLo, Math.min(nodeHi, this.n - 1));
  }

  private mark(node: number, state: string): void {
    this.tree.mark(node, state);
    this.marked.push(node);
  }

  /** Remove the marks the previous operation left on the tree. */
  private clearMarks(): void {
    for (const node of this.marked) {
      this.tree.mark(node, 'idle');
    }
    this.marked = [];
  }

  /** The values, untraced. */
  toArray(): number[] {
    return this.values.toArray();
  }
}

type Operation = [string, ...number[]];

function apply(tree: SegmentTree, operation: Operation): void {
  const name = operation[0];
  if (name === 'range_sum') {
    tree.rangeSum(operation[1], operation[2]);
  } else if (name === 'update') {
    tree.update(operation[1], operation[2]);
  }
}

export function run(input: { values: number[]; operations: Operation[] }, t: Tracer): void {
  const tree = new SegmentTree(t, input.values);
  for (const operation of input.operations) {
    apply(tree, operation);
  }
}
