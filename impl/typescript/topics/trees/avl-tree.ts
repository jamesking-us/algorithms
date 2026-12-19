// An AVL tree: a binary search tree that rotates after every insert to stay balanced.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

export class AvlTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly heights: number[] = []; // levels in the subtree under each node, by node id

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** Add a key and restore the balance. Returns false if it was already there. */
  insert(key: number): boolean {
    if (this.root === null) {
      this.root = this.create(key);
      this.nodes.pointer('root', this.root);
      return true;
    }
    // Walk down as in any binary search tree, remembering the path.
    const path: TracedNode[] = [];
    let cur = this.root;
    while (true) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (key === here) {
        this.nodes.drop('cur');
        return false;
      }
      path.push(cur);
      if (key < here) {
        if (cur.left === null) {
          cur.left = this.create(key);
          break;
        }
        cur = cur.left;
      } else {
        if (cur.right === null) {
          cur.right = this.create(key);
          break;
        }
        cur = cur.right;
      }
    }
    this.nodes.drop('cur');

    // Walk back up the path: only these nodes have a subtree that grew.
    while (path.length > 0) {
      const node = path.pop()!;
      const top = this.rebalance(node);
      if (top !== node) {
        // A rotation put another node on top of this subtree: tell whoever points to it.
        if (path.length === 0) {
          this.root = top;
          this.nodes.pointer('root', this.root);
        } else if (path[path.length - 1].left === node) {
          path[path.length - 1].left = top;
        } else {
          path[path.length - 1].right = top;
        }
        node.mark('idle');
      }
    }
    return true;
  }

  /** Rotate if one side of `node` is two levels taller. Returns the top of the subtree. */
  rebalance(node: TracedNode): TracedNode {
    this.updateHeight(node);
    const balance = this.height(node.left) - this.height(node.right);
    if (balance > 1) {
      node.mark('active');
      let child = node.left!;
      if (this.height(child.left) >= this.height(child.right)) {
        this.t.note(`Left-left case: rotate right at ${node.peek()}`);
      } else {
        this.t.note(`Left-right case: rotate left at ${child.peek()}, then right at ${node.peek()}`);
        child = this.rotateLeft(child);
        node.left = child;
      }
      return this.rotateRight(node);
    }
    if (balance < -1) {
      node.mark('active');
      let child = node.right!;
      if (this.height(child.right) >= this.height(child.left)) {
        this.t.note(`Right-right case: rotate left at ${node.peek()}`);
      } else {
        this.t.note(`Right-left case: rotate right at ${child.peek()}, then left at ${node.peek()}`);
        child = this.rotateRight(child);
        node.right = child;
      }
      return this.rotateLeft(node);
    }
    return node;
  }

  /** Lift the left child above `node`. The caller links the returned node in its place. */
  rotateRight(node: TracedNode): TracedNode {
    const pivot = node.left!;
    node.left = pivot.right; // the keys between the two change sides
    pivot.right = node;
    this.updateHeight(node);
    this.updateHeight(pivot);
    return pivot;
  }

  /** Lift the right child above `node`. The caller links the returned node in its place. */
  rotateLeft(node: TracedNode): TracedNode {
    const pivot = node.right!;
    node.right = pivot.left; // the keys between the two change sides
    pivot.left = node;
    this.updateHeight(node);
    this.updateHeight(pivot);
    return pivot;
  }

  /** Is the key in the tree? The same search as in any binary search tree. */
  contains(key: number): boolean {
    if (this.root === null) {
      return false;
    }
    let cur: TracedNode | null = this.root;
    let found = false;
    while (cur !== null && !found) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (key === here) {
        found = true;
      } else if (key < here) {
        cur = cur.left;
      } else {
        cur = cur.right;
      }
    }
    this.nodes.drop('cur');
    return found;
  }

  /** A new leaf. Its subtree is one level tall. */
  create(key: number): TracedNode {
    this.heights.push(1);
    const node = this.nodes.create(key);
    node.note('h=1');
    return node;
  }

  /** The number of levels in the subtree under `node`; 0 for an empty subtree. */
  height(node: TracedNode | null): number {
    return node === null ? 0 : this.heights[node.id];
  }

  updateHeight(node: TracedNode): void {
    const height = 1 + Math.max(this.height(node.left), this.height(node.right));
    if (height !== this.heights[node.id]) {
      this.heights[node.id] = height;
      node.note(`h=${height}`);
    }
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
  const tree = new AvlTree(t);
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      tree.insert(key);
    } else if (name === 'contains') {
      tree.contains(key);
    }
  }
}
