// A segment tree with lazy propagation: add a number to every value in a range, or sum any range, in O(log n).
import type { TracedArray, TracedNode, TracedNodes, Tracer } from '#algoviz';

/** +3 or -2, or nothing for no tag. */
function tagText(tag: number): string {
  if (tag === 0) {
    return '';
  }
  return tag > 0 ? `+${tag}` : String(tag);
}

/**
 * Range sums over an array of integers, with range additions.
 *
 * Each node stands for a stretch values[lo..hi] and holds its sum. A node above the leaves
 * may also hold a pending addition, its tag (shown beside it): an amount already added to
 * every value of the stretch, and so to the node's sum, but not yet to the sums below it.
 * Before anything goes below a tagged node, the tag is pushed down to its two children.
 */
export class LazySegmentTree {
  private readonly t: Tracer;
  private readonly n: number;
  private readonly values: TracedArray;
  private readonly nodes: TracedNodes;
  private readonly pending: number[] = []; // the tag of each node, by node id
  private marked: TracedNode[] = []; // nodes the last operation marked
  private readonly root: TracedNode;

  constructor(t: Tracer, values: readonly number[]) {
    this.t = t;
    this.n = values.length;
    this.values = t.array('values', values);
    this.nodes = t.nodes('tree', 'tree');
    t.note('Build: each node gets the sum of its stretch, from its two children');
    this.root = this.build(0, this.n - 1);
    this.nodes.pointer('root', this.root);
    t.note('From here on, values keeps the starting values: additions are recorded only in the tree');
  }

  /** The subtree for values[lo..hi]. */
  private build(lo: number, hi: number): TracedNode {
    if (lo === hi) {
      return this.create(this.values.get(lo));
    }
    const node = this.create(0);
    const mid = Math.floor((lo + hi) / 2);
    const left = this.build(lo, mid);
    node.left = left;
    const right = this.build(mid + 1, hi);
    node.right = right;
    const leftSum = left.value;
    const rightSum = right.value;
    node.value = leftSum + rightSum;
    return node;
  }

  /** Add delta to every one of values[lo..hi]. */
  rangeAdd(lo: number, hi: number, delta: number): void {
    this.start(lo, hi);
    this.t.note(`Add ${delta} to every value from ${lo} to ${hi}`);
    this.add(this.root, 0, this.n - 1, lo, hi, delta);
  }

  private add(node: TracedNode, nodeLo: number, nodeHi: number, lo: number, hi: number, delta: number): void {
    this.showSpan(nodeLo, nodeHi);
    if (hi < nodeLo || nodeHi < lo) {
      this.mark(node, 'rejected'); // no overlap: nothing here changes
      return;
    }
    if (lo <= nodeLo && nodeHi <= hi) {
      this.mark(node, 'path'); // entirely inside: change the sum, leave a tag for the children, stop
      this.apply(node, nodeLo, nodeHi, delta);
      return;
    }
    this.mark(node, 'active'); // partly inside: the children must be right before they are changed
    this.pushDown(node, nodeLo, nodeHi);
    const mid = Math.floor((nodeLo + nodeHi) / 2);
    this.add(node.left!, nodeLo, mid, lo, hi, delta);
    this.add(node.right!, mid + 1, nodeHi, lo, hi, delta);
    const leftSum = node.left!.value;
    const rightSum = node.right!.value;
    node.value = leftSum + rightSum;
  }

  /** The sum of values[lo..hi], both ends included, with every addition so far. */
  rangeSum(lo: number, hi: number): number {
    this.start(lo, hi);
    const total = this.sum(this.root, 0, this.n - 1, lo, hi);
    this.t.set('sum', total);
    return total;
  }

  private sum(node: TracedNode, nodeLo: number, nodeHi: number, lo: number, hi: number): number {
    this.showSpan(nodeLo, nodeHi);
    if (hi < nodeLo || nodeHi < lo) {
      this.mark(node, 'rejected');
      return 0;
    }
    if (lo <= nodeLo && nodeHi <= hi) {
      this.mark(node, 'path'); // its sum already includes its own tag and every tag above it
      return node.value;
    }
    this.mark(node, 'active');
    this.pushDown(node, nodeLo, nodeHi);
    const mid = Math.floor((nodeLo + nodeHi) / 2);
    const left = this.sum(node.left!, nodeLo, mid, lo, hi);
    const right = this.sum(node.right!, mid + 1, nodeHi, lo, hi);
    return left + right;
  }

  /** Add delta to every value under the node: its sum grows by delta per value, and the children are owed delta. */
  private apply(node: TracedNode, nodeLo: number, nodeHi: number, delta: number): void {
    const old = node.value;
    node.value = old + delta * (nodeHi - nodeLo + 1);
    if (nodeLo < nodeHi) {
      this.setPending(node, this.pending[node.id] + delta);
    }
  }

  /** Hand the node's tag to its two children, so that their sums are right. */
  private pushDown(node: TracedNode, nodeLo: number, nodeHi: number): void {
    const tag = this.pending[node.id];
    if (tag === 0) {
      return;
    }
    this.t.note(`Push the tag ${tagText(tag)} down to both children before going below`);
    const mid = Math.floor((nodeLo + nodeHi) / 2);
    this.apply(node.left!, nodeLo, mid, tag);
    this.apply(node.right!, mid + 1, nodeHi, tag);
    this.setPending(node, 0);
  }

  private setPending(node: TracedNode, tag: number): void {
    this.pending[node.id] = tag;
    node.note(tagText(tag));
  }

  private create(value: number): TracedNode {
    this.pending.push(0);
    return this.nodes.create(value);
  }

  /** Clear the previous operation's marks and show the new range. */
  private start(lo: number, hi: number): void {
    for (const node of this.marked) {
      node.mark('idle');
    }
    this.marked = [];
    this.values.range('query', lo, hi);
  }

  /** Show which of the values a tree node stands for. */
  private showSpan(nodeLo: number, nodeHi: number): void {
    this.values.range('node', nodeLo, nodeHi);
  }

  private mark(node: TracedNode, state: string): void {
    node.mark(state);
    this.marked.push(node);
  }

  /** The values with every addition applied, untraced: each leaf plus the tags above it. */
  current(): number[] {
    const found: number[] = [];
    const walk = (node: TracedNode, owed: number, lo: number, hi: number): void => {
      if (lo === hi) {
        found.push(node.peek() + owed);
        return;
      }
      owed += this.pending[node.id];
      const mid = Math.floor((lo + hi) / 2);
      walk(node.left!, owed, lo, mid);
      walk(node.right!, owed, mid + 1, hi);
    };
    walk(this.root, 0, 0, this.n - 1);
    return found;
  }
}

type Operation = [string, ...number[]];

export function run(input: { values: number[]; operations: Operation[] }, t: Tracer): void {
  const tree = new LazySegmentTree(t, input.values);
  for (const operation of input.operations) {
    if (operation[0] === 'add') {
      tree.rangeAdd(operation[1], operation[2], operation[3]);
    } else if (operation[0] === 'sum') {
      tree.rangeSum(operation[1], operation[2]);
    }
  }
}
