// A binary search tree: smaller keys to the left of every node, larger keys to the right.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

export class BinarySearchTree {
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;

  constructor(t: Tracer) {
    this.nodes = t.nodes('tree', 'tree');
  }

  /** Add a key. Returns false if it was already there. */
  insert(key: number): boolean {
    if (this.root === null) {
      this.root = this.nodes.create(key);
      this.nodes.pointer('root', this.root);
      return true;
    }
    let cur = this.root;
    while (true) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (key === here) {
        this.nodes.drop('cur');
        return false;
      }
      if (key < here) {
        if (cur.left === null) {
          cur.left = this.nodes.create(key);
          break;
        }
        cur = cur.left;
      } else {
        if (cur.right === null) {
          cur.right = this.nodes.create(key);
          break;
        }
        cur = cur.right;
      }
    }
    this.nodes.drop('cur');
    return true;
  }

  /** Is the key in the tree? Each comparison discards one whole subtree. */
  contains(key: number): boolean {
    let cur = this.root;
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

  /** Remove a key. Returns false if it was not there. */
  remove(key: number): boolean {
    let parent: TracedNode | null = null;
    let cur = this.root;
    while (cur !== null) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (key === here) {
        break;
      }
      parent = cur;
      cur = key < here ? cur.left : cur.right;
    }
    if (cur === null) {
      this.nodes.drop('cur');
      return false;
    }

    if (cur.left !== null && cur.right !== null) {
      // Two children: copy up the next larger key, then remove the node it came from.
      parent = cur;
      let successor = cur.right;
      this.nodes.pointer('successor', successor);
      while (successor.left !== null) {
        parent = successor;
        successor = successor.left;
        this.nodes.pointer('successor', successor);
      }
      const moved = successor.value;
      cur.value = moved;
      cur = successor;
      this.nodes.drop('successor');
      this.nodes.pointer('cur', cur);
    }

    // Now cur has at most one child, which takes its place.
    const child = cur.left !== null ? cur.left : cur.right;
    if (parent === null) {
      this.root = child;
      this.nodes.pointer('root', this.root);
    } else if (parent.left === cur) {
      parent.left = child;
    } else {
      parent.right = child;
    }
    this.nodes.drop('cur');
    this.nodes.free(cur);
    return true;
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
  const tree = new BinarySearchTree(t);
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      tree.insert(key);
    } else if (name === 'contains') {
      tree.contains(key);
    } else if (name === 'remove') {
      tree.remove(key);
    }
  }
}
