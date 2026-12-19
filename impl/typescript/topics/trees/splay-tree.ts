// A splay tree: a binary search tree that rotates every key it touches up to the root.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * Keys in a binary search tree with no balance information at all.
 *
 * Every operation ends by splaying: the node it reached is rotated to the root, two levels
 * at a time. Keys used recently are therefore near the top, and a long path gets about
 * half as long each time it is walked.
 */
export class SplayTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** Is the key in the tree? Either way, the last node on the walk becomes the root. */
  contains(key: number): boolean {
    if (this.root === null) {
      return false;
    }
    const path = this.descend(key);
    const found = path[path.length - 1].peek() === key;
    if (!found) {
      this.t.note(`${key} is not in the tree: splay the last node on the way, ${path[path.length - 1].peek()}`);
    }
    this.splay(path);
    return found;
  }

  /** Add a key as a leaf and splay it to the root. Returns false if it was already there. */
  insert(key: number): boolean {
    if (this.root === null) {
      this.root = this.nodes.create(key);
      this.nodes.pointer('root', this.root);
      return true;
    }
    const path = this.descend(key);
    const last = path[path.length - 1];
    const added = last.peek() !== key;
    if (added) {
      const node = this.nodes.create(key);
      if (key < last.peek()) {
        last.left = node;
      } else {
        last.right = node;
      }
      path.push(node);
      this.nodes.pointer('cur', node);
    }
    this.splay(path);
    return added;
  }

  /** Splay the key to the root, cut the root out and join its two subtrees. False if it was not there. */
  remove(key: number): boolean {
    if (this.root === null) {
      return false;
    }
    let path = this.descend(key);
    const found = path[path.length - 1].peek() === key;
    if (!found) {
      this.t.note(`${key} is not in the tree: splay the last node on the way, ${path[path.length - 1].peek()}`);
    }
    this.splay(path);
    if (!found) {
      return false;
    }
    const old: TracedNode = this.root;
    if (old.left === null) {
      this.t.note(`Remove the root ${key}: nothing is smaller, so its right subtree is the whole tree`);
      this.root = old.right;
    } else {
      this.t.note(`Remove the root ${key}: splay the largest smaller key to the top of the left subtree, `
        + 'then hang the right subtree from it');
      path = [old];
      let cur: TracedNode | null = old.left;
      while (cur !== null) {
        this.nodes.pointer('cur', cur);
        path.push(cur);
        cur = cur.right;
      }
      this.splay(path, 1);
      const top = old.left!; // the largest key on the left: it has no right child
      if (old.right !== null) {
        top.right = old.right;
      }
      this.root = top;
    }
    this.nodes.pointer('root', this.root);
    this.nodes.free(old);
    return true;
  }

  /** Walk down towards the key. The path ends at its node, or at the last node before the walk fell off. */
  descend(key: number): TracedNode[] {
    const path: TracedNode[] = [];
    let cur = this.root;
    while (cur !== null) {
      this.nodes.pointer('cur', cur);
      path.push(cur);
      const here = cur.value;
      if (key === here) {
        break;
      }
      cur = key < here ? cur.left : cur.right;
    }
    this.t.set('depth', path.length - 1);
    return path;
  }

  /** Rotate the last node of the path up until only the first `keep` nodes of the path are above it. */
  splay(path: TracedNode[], keep: number = 0): void {
    const node = path.pop()!;
    while (path.length > keep) {
      const parent = path.pop()!;
      if (path.length === keep) {
        const side = parent.left === node ? 'right' : 'left';
        this.t.note(`Zig: ${node.peek()} is one level below the top: a single rotation, ${side} at ${parent.peek()}`);
        this.rotateUp(node, parent, path.length > 0 ? path[path.length - 1] : null);
        break;
      }
      const grand = path.pop()!;
      const above = path.length > 0 ? path[path.length - 1] : null;
      const nodeIsLeft = parent.left === node;
      const parentIsLeft = grand.left === parent;
      if (nodeIsLeft === parentIsLeft) {
        const side = nodeIsLeft ? 'right' : 'left';
        this.t.note(`Zig-zig: ${node.peek()} and its parent ${parent.peek()} are both ${nodeIsLeft ? 'left' : 'right'} `
          + `children: rotate ${side} at ${grand.peek()}, then ${side} at ${parent.peek()}`);
        this.rotateUp(parent, grand, above);
        this.rotateUp(node, parent, above);
      } else {
        const first = nodeIsLeft ? 'right' : 'left';
        const second = nodeIsLeft ? 'left' : 'right';
        this.t.note(`Zig-zag: ${node.peek()} is a ${nodeIsLeft ? 'left' : 'right'} child and its parent `
          + `${parent.peek()} a ${parentIsLeft ? 'left' : 'right'} child: `
          + `rotate ${first} at ${parent.peek()}, then ${second} at ${grand.peek()}`);
        this.rotateUp(node, parent, grand);
        this.rotateUp(node, grand, above);
      }
    }
    this.nodes.drop('cur');
  }

  /** Rotate `node` over its parent, then hang it where the parent was: under `above`, or as the root. */
  rotateUp(node: TracedNode, parent: TracedNode, above: TracedNode | null): void {
    if (parent.left === node) {
      parent.left = node.right; // the keys between the two change sides
      node.right = parent;
    } else {
      parent.right = node.left; // the keys between the two change sides
      node.left = parent;
    }
    if (above === null) {
      this.root = node;
      this.nodes.pointer('root', this.root);
    } else if (above.left === parent) {
      above.left = node;
    } else {
      above.right = node;
    }
  }

  /** The number of levels in the tree, untraced. */
  height(): number {
    let tallest = 0;
    const stack: [TracedNode, number][] = this.root !== null ? [[this.root, 1]] : [];
    while (stack.length > 0) {
      const [node, level] = stack.pop()!;
      tallest = Math.max(tallest, level);
      for (const child of [node.left, node.right]) {
        if (child !== null) {
          stack.push([child, level + 1]);
        }
      }
    }
    return tallest;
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
  const tree = new SplayTree(t);
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      tree.insert(key);
    } else if (name === 'contains') {
      tree.contains(key);
    } else if (name === 'remove') {
      tree.remove(key);
    }
    t.set('height', tree.height());
  }
}
