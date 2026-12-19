// An order statistic tree: a binary search tree in which every node knows the size of its subtree, so the k-th smallest key and the rank of a key are each one walk down.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * Distinct integer keys in a binary search tree (not rebalanced), each node augmented with its subtree size.
 *
 * size(node) = size(node.left) + 1 + size(node.right), shown beside each node as s=.
 * The keys smaller than a node's key within its subtree are exactly those in its left
 * subtree, so size(node.left) says where the node's key stands among them.
 */
export class OrderStatisticTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly sizes: number[] = []; // the subtree size of each node, by node id
  private marked: TracedNode[] = []; // nodes the last operation marked

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
    t.legend('visited', 'Counted as smaller');
    t.legend('rejected', 'Larger');
  }

  size(node: TracedNode | null): number {
    return node === null ? 0 : this.sizes[node.id];
  }

  setSize(node: TracedNode, size: number): void {
    this.sizes[node.id] = size;
    node.note(`s=${size}`);
  }

  /** Add a key as a new leaf, then add one to the size of every node above it. False if it was there. */
  insert(key: number): boolean {
    this.clearMarks();
    if (this.root === null) {
      this.root = this.create(key);
      this.nodes.pointer('root', this.root);
      return true;
    }
    const path: TracedNode[] = [];
    let cur: TracedNode | null = this.root;
    while (cur !== null) {
      this.nodes.pointer('cur', cur);
      const here: number = cur.value;
      if (key === here) {
        this.t.note(`${key} is already stored: nothing changes`);
        this.nodes.drop('cur');
        return false;
      }
      path.push(cur);
      cur = key < here ? cur.left : cur.right;
    }
    const node = this.create(key);
    if (key < path[path.length - 1].peek()) {
      path[path.length - 1].left = node;
    } else {
      path[path.length - 1].right = node;
    }
    this.nodes.pointer('cur', node);
    // Each node on the path now has one more key below it.
    for (const above of [...path].reverse()) {
      this.nodes.pointer('cur', above);
      this.setSize(above, this.size(above) + 1);
    }
    this.nodes.drop('cur');
    return true;
  }

  /** The k-th smallest key, counting from 1, or null if there are fewer than k keys. */
  select(k: number): number | null {
    this.clearMarks();
    if (k < 1 || k > this.size(this.root)) {
      this.t.note(`There are ${this.size(this.root)} keys: no key is number ${k}`);
      return null;
    }
    this.t.set('k', k);
    let cur = this.root!;
    while (true) {
      this.nodes.pointer('cur', cur);
      const smaller = this.size(cur.left); // keys below cur that are smaller than cur's key
      if (k <= smaller) {
        this.mark(cur, 'rejected'); // this key and all to its right are too large
        cur = cur.left!;
      } else if (k === smaller + 1) {
        break;
      } else {
        const left = cur.left;
        if (left !== null) {
          this.mark(left, 'visited');
        }
        this.mark(cur, 'visited');
        k -= smaller + 1; // skip this node and its left subtree
        this.t.set('k', k);
        cur = cur.right!;
      }
    }
    const key = cur.value;
    this.mark(cur, 'path');
    this.nodes.drop('cur');
    return key;
  }

  /** The key's position in sorted order, counting from 1: one more than the number of smaller keys stored. */
  rank(key: number): number {
    this.clearMarks();
    let smaller = 0;
    this.t.set('smaller', smaller);
    let found = false;
    let cur = this.root;
    while (cur !== null && !found) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (key < here) {
        this.mark(cur, 'rejected');
        cur = cur.left;
      } else {
        const left = cur.left;
        if (left !== null) {
          this.mark(left, 'visited');
        }
        smaller += this.size(left); // the whole left subtree is smaller
        if (key === here) {
          this.mark(cur, 'path');
          found = true;
        } else {
          this.mark(cur, 'visited');
          smaller += 1;
          cur = cur.right;
        }
        this.t.set('smaller', smaller);
      }
    }
    if (this.root !== null) {
      this.nodes.drop('cur');
    }
    if (found) {
      this.t.note(`${key} is number ${smaller + 1} in sorted order`);
    } else {
      this.t.note(`${key} is not stored. ${smaller} keys are smaller, so it would be number ${smaller + 1}`);
    }
    return smaller + 1;
  }

  private create(key: number): TracedNode {
    const node = this.nodes.create(key);
    this.sizes.push(1);
    node.note('s=1');
    return node;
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

  /** The keys in increasing order, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    const stack: TracedNode[] = [];
    let node = this.root;
    while (stack.length > 0 || node !== null) {
      while (node !== null) {
        stack.push(node);
        node = node.left;
      }
      const top = stack.pop()!;
      keys.push(top.peek());
      node = top.right;
    }
    return keys;
  }
}

export function run(input: { operations: [string, number][] }, t: Tracer): void {
  const tree = new OrderStatisticTree(t);
  for (const [name, argument] of input.operations) {
    if (name === 'insert') {
      tree.insert(argument);
    } else if (name === 'select') {
      tree.select(argument);
    } else if (name === 'rank') {
      tree.rank(argument);
    }
  }
}
