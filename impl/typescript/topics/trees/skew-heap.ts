// A skew heap: a self-adjusting min-heap that merges along right spines and always swaps children.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * A min-heap of integers as a heap-ordered binary tree, with no balance information at all.
 *
 * Merge walks down the right spines of the two heaps, as a leftist heap does, but instead of
 * checking which side is shorter it swaps the children of every node on the way. A long
 * right spine can appear, but merging along it swaps it over to the left, so a run of
 * operations costs O(log n) each on average. On screen, each right subtree is cut off while
 * it is merged, so the heaps waiting to be merged stand apart.
 */
export class SkewHeap {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly name: string; // for the numbers shown
  private readonly pointer: string; // for the tag on its root
  private root: TracedNode | null = null;
  private size = 0;

  constructor(t: Tracer, nodes: TracedNodes, name: string, pointer: string) {
    this.t = t;
    this.nodes = nodes;
    this.name = name;
    this.pointer = pointer;
  }

  /** Merge two heaps: the smaller root stays on top, its right subtree merges with the other heap, and the children swap. */
  merge(a: TracedNode | null, b: TracedNode | null): TracedNode | null {
    if (a === null) {
      return b;
    }
    if (b === null) {
      return a;
    }
    this.t.enter('merge', { a: a.peek(), b: b.peek() });
    const aKey = a.value;
    const bKey = b.value;
    if (bKey < aKey) {
      const held = a;
      a = b;
      b = held; // a is the root with the smaller key
    }
    const rest = a.right;
    if (rest !== null) {
      a.right = null; // cut the right subtree off: it merges with b
    }
    const merged = this.merge(rest, b);
    const left = a.left;
    a.left = merged; // swap the children: the merged heap goes on the left,
    if (left !== null) {
      a.right = left; // and the old left subtree moves right
    }
    this.t.exit();
    return a;
  }

  /** A new key is a heap of one node: merge it in. */
  insert(key: number): void {
    const node = this.nodes.create(key);
    this.root = this.merge(this.root, node);
    this.size += 1;
    this.show();
  }

  /** Remove the root, the smallest key, and merge its two subtrees. */
  extractMin(): number | null {
    if (this.root === null) {
      this.t.note('The heap is empty: nothing to extract');
      return null;
    }
    const top = this.root;
    const key = top.peek();
    this.t.set('extracted', key);
    const left = top.left;
    const right = top.right;
    this.nodes.free(top);
    this.root = this.merge(left, right);
    this.size -= 1;
    this.show();
    return key;
  }

  /** Take in every key of another heap, with one merge. */
  union(other: SkewHeap): void {
    this.t.note(`Merge the two heaps, ${this.size} and ${other.size} keys, along their right spines`);
    this.nodes.drop(other.pointer);
    this.root = this.merge(this.root, other.root);
    this.size += other.size;
    other.root = null;
    other.size = 0;
    this.t.set(`size of ${other.name}`, null);
    this.t.set(`right spine of ${other.name}`, null);
    this.show();
  }

  /** Point at the root, and show the size and the length of the right spine. */
  show(): void {
    this.nodes.pointer(this.pointer, this.root);
    let spine = 0;
    let node = this.root;
    while (node !== null) {
      spine += 1;
      node = node.right;
    }
    this.t.set(`size of ${this.name}`, this.size);
    this.t.set(`right spine of ${this.name}`, spine);
  }
}

type Operation = [string, ...number[]];

export function run(input: { first: number[]; second?: number[]; operations: Operation[] }, t: Tracer): void {
  const nodes = t.nodes('heap', 'tree');
  const two = input.second !== undefined;
  const heap = new SkewHeap(t, nodes, two ? 'H1' : 'H', 'root');
  for (const key of input.first) {
    heap.insert(key);
  }
  const other = new SkewHeap(t, nodes, 'H2', 'H2');
  for (const key of input.second ?? []) {
    other.insert(key);
  }
  for (const operation of input.operations) {
    if (operation[0] === 'insert') {
      heap.insert(operation[1]);
    } else if (operation[0] === 'extract_min') {
      heap.extractMin();
    } else if (operation[0] === 'union' && two) {
      heap.union(other);
    }
  }
}
