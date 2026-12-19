// A red-black tree: a binary search tree kept balanced by colouring nodes and a few rotations.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const RED = 'red';
const BLACK = 'black';

/**
 * Keys in a binary search tree that obeys the red-black rules.
 *
 * 1. Every node is red or black, and the root is black.
 * 2. A red node never has a red child.
 * 3. Every path from the root down to an empty place passes the same number of black nodes.
 */
export class RedBlackTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly red: boolean[] = []; // the colour of each node, by node id

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** Add a key and repair the colours. Returns false if it was already there. */
  insert(key: number): boolean {
    if (this.root === null) {
      this.root = this.create(key);
      this.nodes.pointer('root', this.root);
      this.paint(this.root, BLACK);
      return true;
    }
    // Walk down as in any binary search tree, remembering the path.
    const path: TracedNode[] = [];
    let cur = this.root;
    let node: TracedNode;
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
          node = cur.left!;
          break;
        }
        cur = cur.left;
      } else {
        if (cur.right === null) {
          cur.right = this.create(key);
          node = cur.right!;
          break;
        }
        cur = cur.right;
      }
    }
    this.nodes.drop('cur');
    this.repair(node, path);
    return true;
  }

  /** `node` is red. While its parent is red too, push the problem up or rotate it away. */
  repair(node: TracedNode, path: TracedNode[]): void {
    while (path.length > 0 && this.isRed(path[path.length - 1])) {
      let parent = path.pop()!;
      const grandparent = path.pop()!; // exists and is black: a red parent is never the root
      const onLeft = grandparent.left === parent;
      const uncle = onLeft ? grandparent.right : grandparent.left;
      if (uncle !== null && this.isRed(uncle)) {
        this.t.note(
          `${node.peek()} and its parent ${parent.peek()} are both red, and the uncle ${uncle.peek()} is red: `
            + 'recolour and move up',
        );
        this.paint(parent, BLACK);
        this.paint(uncle, BLACK);
        this.paint(grandparent, RED);
        node = grandparent;
        continue;
      }
      let top: TracedNode;
      if (onLeft) {
        if (parent.right === node) {
          this.t.note(
            `${node.peek()} and its parent ${parent.peek()} are both red, the uncle is black, `
              + `and ${node.peek()} is on the inside: rotate left at ${parent.peek()} first`,
          );
          grandparent.left = this.rotateLeft(parent);
          parent = node;
        }
        this.t.note(`Rotate right at ${grandparent.peek()} and swap the colours of ${parent.peek()} and ${grandparent.peek()}`);
        top = this.rotateRight(grandparent);
      } else {
        if (parent.left === node) {
          this.t.note(
            `${node.peek()} and its parent ${parent.peek()} are both red, the uncle is black, `
              + `and ${node.peek()} is on the inside: rotate right at ${parent.peek()} first`,
          );
          grandparent.right = this.rotateRight(parent);
          parent = node;
        }
        this.t.note(`Rotate left at ${grandparent.peek()} and swap the colours of ${parent.peek()} and ${grandparent.peek()}`);
        top = this.rotateLeft(grandparent);
      }
      // A rotation put another node on top of this subtree: tell whoever points to it.
      if (path.length === 0) {
        this.root = top;
        this.nodes.pointer('root', this.root);
      } else if (path[path.length - 1].left === grandparent) {
        path[path.length - 1].left = top;
      } else {
        path[path.length - 1].right = top;
      }
      this.paint(parent, BLACK);
      this.paint(grandparent, RED);
      return;
    }
    if (path.length === 0 && this.isRed(node)) {
      this.t.note(`${node.peek()} is the root: colour it black`);
      this.paint(node, BLACK);
    }
  }

  /** Lift the left child above `node`. The caller links the returned node in its place. */
  rotateRight(node: TracedNode): TracedNode {
    const pivot = node.left!;
    node.left = pivot.right; // the keys between the two change sides
    pivot.right = node;
    return pivot;
  }

  /** Lift the right child above `node`. The caller links the returned node in its place. */
  rotateLeft(node: TracedNode): TracedNode {
    const pivot = node.right!;
    node.right = pivot.left; // the keys between the two change sides
    pivot.left = node;
    return pivot;
  }

  /** Is the key in the tree? The same search as in any binary search tree; colours play no part. */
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

  /** A new leaf. It is red, which leaves the count of black nodes on every path as it was. */
  create(key: number): TracedNode {
    this.red.push(true);
    const node = this.nodes.create(key);
    node.colour(RED);
    return node;
  }

  /** An empty place counts as black. */
  isRed(node: TracedNode | null): boolean {
    return node !== null && this.red[node.id];
  }

  paint(node: TracedNode, colour: string): void {
    this.red[node.id] = colour === RED;
    node.colour(colour);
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
  const tree = new RedBlackTree(t);
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      tree.insert(key);
    } else if (name === 'contains') {
      tree.contains(key);
    }
  }
}
