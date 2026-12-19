// A persistent segment tree: each point update makes a new version by copying one path of nodes, and every old version can still be queried.
import type { TracedArray, TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * Range sums over every version of an array of integers.
 *
 * A node stands for a stretch values[lo..hi] and holds its sum. Nodes are never changed
 * once they are finished. An update copies the nodes on the path from a version's root
 * down to the changed leaf, about log n of them; each copy links to one new child and
 * to one old child that the two versions share. A version is nothing but its root.
 */
export class PersistentSegmentTree {
  private readonly t: Tracer;
  private readonly n: number;
  private readonly values: TracedArray;
  private readonly nodes: TracedNodes;
  private readonly roots: TracedNode[] = []; // the root of each version
  private marked: TracedNode[] = []; // nodes the last operation marked

  constructor(t: Tracer, values: readonly number[]) {
    this.t = t;
    this.n = values.length;
    this.values = t.array('values', values);
    this.nodes = t.nodes('tree', 'tree');
    t.legend('frontier', 'New copy');
    t.legend('tree', 'Shared');
    t.note('Build version 0: each node gets the sum of its stretch, from its two children');
    this.addVersion(this.build(0, this.n - 1));
    t.note('The values show version 0. A new version writes nothing here: only new nodes');
  }

  /** The subtree for values[lo..hi]. */
  private build(lo: number, hi: number): TracedNode {
    if (lo === hi) {
      return this.nodes.create(this.values.get(lo));
    }
    const node = this.nodes.create(0);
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

  /** A new version: `version` with values[index] set to `value`. Returns its number. */
  update(version: number, index: number, value: number): number {
    this.clearMarks();
    this.values.range('query', 0, -1);
    this.t.note(`Version ${this.roots.length}: version ${version} with position ${index} set to ${value}`);
    const root = this.updateIn(this.roots[version], 0, this.n - 1, index, value);
    this.addVersion(root);
    return this.roots.length - 1;
  }

  /** A copy of the old subtree for values[lo..hi] with values[index] changed. Only the path is copied. */
  private updateIn(old: TracedNode, lo: number, hi: number, index: number, value: number): TracedNode {
    this.showSpan(lo, hi);
    if (lo === hi) {
      const leaf = this.nodes.create(value);
      this.mark(leaf, 'frontier');
      return leaf;
    }
    const copy = this.nodes.create(old.value); // the same sum for now, and soon the same children but one
    this.mark(copy, 'frontier');
    const mid = Math.floor((lo + hi) / 2);
    if (index <= mid) {
      const shared = old.right!;
      copy.right = shared;
      this.mark(shared, 'tree');
      const changed = this.updateIn(old.left!, lo, mid, index, value);
      copy.left = changed;
    } else {
      const shared = old.left!;
      copy.left = shared;
      this.mark(shared, 'tree');
      const changed = this.updateIn(old.right!, mid + 1, hi, index, value);
      copy.right = changed;
    }
    this.showSpan(lo, hi);
    const leftSum = copy.left!.value;
    const rightSum = copy.right!.value;
    copy.value = leftSum + rightSum;
    return copy;
  }

  /** The sum of values[lo..hi] in the given version, both ends included. */
  rangeSum(version: number, lo: number, hi: number): number {
    this.clearMarks();
    this.values.range('query', lo, hi);
    this.t.note(`Sum positions ${lo} to ${hi} in version ${version}, starting from its root`);
    const total = this.sum(this.roots[version], 0, this.n - 1, lo, hi);
    this.t.set('sum', total);
    return total;
  }

  private sum(node: TracedNode, nodeLo: number, nodeHi: number, lo: number, hi: number): number {
    this.showSpan(nodeLo, nodeHi);
    if (hi < nodeLo || nodeHi < lo) {
      this.mark(node, 'rejected'); // no overlap
      return 0;
    }
    if (lo <= nodeLo && nodeHi <= hi) {
      this.mark(node, 'path'); // entirely inside: its sum is used whole
      return node.value;
    }
    this.mark(node, 'active');
    const mid = Math.floor((nodeLo + nodeHi) / 2);
    const left = this.sum(node.left!, nodeLo, mid, lo, hi);
    const right = this.sum(node.right!, mid + 1, nodeHi, lo, hi);
    return left + right;
  }

  private addVersion(root: TracedNode): void {
    this.nodes.pointer(`v${this.roots.length}`, root);
    this.roots.push(root);
  }

  /** Show which of the positions a tree node stands for. */
  private showSpan(nodeLo: number, nodeHi: number): void {
    this.values.range('node', nodeLo, nodeHi);
  }

  private mark(node: TracedNode, state: string): void {
    node.mark(state);
    this.marked.push(node);
  }

  private clearMarks(): void {
    for (const node of this.marked) {
      node.mark('idle');
    }
    this.marked = [];
  }

  /** The leaves of a version from left to right, untraced. */
  versionValues(version: number): number[] {
    const found: number[] = [];
    const walk = (node: TracedNode, lo: number, hi: number): void => {
      if (lo === hi) {
        found.push(node.peek());
        return;
      }
      const mid = Math.floor((lo + hi) / 2);
      walk(node.left!, lo, mid);
      walk(node.right!, mid + 1, hi);
    };
    walk(this.roots[version], 0, this.n - 1);
    return found;
  }
}

type Operation = [string, ...number[]];

export function run(input: { values: number[]; operations: Operation[] }, t: Tracer): void {
  const tree = new PersistentSegmentTree(t, input.values);
  for (const operation of input.operations) {
    if (operation[0] === 'update') {
      tree.update(operation[1], operation[2], operation[3]);
    } else if (operation[0] === 'sum') {
      tree.rangeSum(operation[1], operation[2], operation[3]);
    }
  }
}
