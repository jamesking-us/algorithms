// A leftist heap: a min-heap as a binary tree whose right spine is kept short, so that two heaps merge quickly.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * A min-heap of integers as a heap-ordered binary tree that leans to the left.
 *
 * The null path length of a node, npl, is the number of links on the shortest path from it
 * down to an empty place: 0 for a node with an empty side, and -1 for the empty tree itself.
 * In a leftist heap no node's left child has a smaller npl than its right child. So the
 * right spine is a shortest way down, and it has at most log2(n + 1) nodes. Every operation
 * is a merge, and a merge walks down the two right spines only. On screen, each right
 * subtree is cut off while it is merged, so the heaps waiting to be merged stand apart.
 */
export class LeftistHeap {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly npl: number[]; // the null path length of each node, by node number, shared by heaps that may merge
  private readonly name: string; // for the numbers shown
  private readonly pointer: string; // for the tag on its root
  private root: TracedNode | null = null;
  private size = 0;

  constructor(t: Tracer, nodes: TracedNodes, npl: number[], name: string, pointer: string) {
    this.t = t;
    this.nodes = nodes;
    this.npl = npl;
    this.name = name;
    this.pointer = pointer;
  }

  nullPathLength(node: TracedNode | null): number {
    return node === null ? -1 : this.npl[node.id];
  }

  /** Merge two heaps: the smaller root stays on top and its right subtree merges with the other heap. */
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
      a.right = null; // cut the right subtree off: it merges with b, and the result hangs here
    }
    const merged = this.merge(rest, b);
    if (this.nullPathLength(a.left) < this.nullPathLength(merged)) {
      this.t.note(`Under ${a.peek()} the merged heap has the larger npl: it goes on the left, `
        + 'and the left child moves right');
      const left = a.left;
      a.left = merged;
      if (left !== null) {
        a.right = left;
      }
    } else {
      a.right = merged;
    }
    const npl = this.nullPathLength(a.right) + 1;
    if (npl !== this.npl[a.id]) {
      this.npl[a.id] = npl;
      a.note(`npl=${npl}`);
    }
    this.t.exit();
    return a;
  }

  /** A new key is a heap of one node: merge it in. */
  insert(key: number): void {
    const node = this.nodes.create(key);
    this.npl.push(0);
    node.note('npl=0');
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
  union(other: LeftistHeap): void {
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

  /** The keys in the order of a walk from the root, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    const stack: (TracedNode | null)[] = [this.root];
    while (stack.length > 0) {
      const node = stack.pop()!;
      if (node !== null) {
        keys.push(node.peek());
        stack.push(node.right);
        stack.push(node.left);
      }
    }
    return keys;
  }
}

type Operation = [string, ...number[]];

export function run(input: { first: number[]; second?: number[]; operations: Operation[] }, t: Tracer): void {
  const nodes = t.nodes('heap', 'tree');
  const two = input.second !== undefined;
  const npl: number[] = [];
  const heap = new LeftistHeap(t, nodes, npl, two ? 'H1' : 'H', 'root');
  for (const key of input.first) {
    heap.insert(key);
  }
  const other = new LeftistHeap(t, nodes, npl, 'H2', 'H2');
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
