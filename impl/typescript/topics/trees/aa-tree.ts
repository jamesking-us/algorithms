// An AA tree: a balanced binary search tree that keeps a level in each node and repairs it with skew and split.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * Keys in a binary search tree that obeys Andersson's level rules.
 *
 * 1. A leaf has level 1.
 * 2. A left child has a level one less than its parent's.
 * 3. A right child has the same level as its parent or one less; a right grandchild has a
 *    smaller level than its grandparent.
 * 4. A node above level 1 has two children.
 *
 * A right child on its parent's level is a horizontal link: the two nodes together are a
 * 3-node of a 2-3 tree. Drawn red, such children make the tree a red-black tree in which
 * only right children may be red.
 */
export class AATree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly level: number[] = []; // the level of each node, by node id
  private readonly red: boolean[] = []; // how each node is painted, by node id

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** An empty place is level 0. */
  levelOf(node: TracedNode | null): number {
    return node === null ? 0 : this.level[node.id];
  }

  /** Add a key as a new leaf, then skew and split every node on the way back up. False if it was there. */
  insert(key: number): boolean {
    const count = this.level.length;
    const top = this.insertAt(this.root, key);
    this.nodes.drop('cur');
    if (top !== this.root) {
      this.root = top;
      this.nodes.pointer('root', this.root);
    }
    this.paint(this.root, 0);
    return this.level.length > count;
  }

  /** Insert into the subtree under `node`, and return the node now at the top of that subtree. */
  insertAt(node: TracedNode | null, key: number): TracedNode {
    if (node === null) {
      return this.create(key);
    }
    this.nodes.pointer('cur', node);
    const here = node.value;
    if (key === here) {
      return node;
    }
    if (key < here) {
      const child = this.insertAt(node.left, key);
      if (child !== node.left) {
        node.left = child;
      }
    } else {
      const child = this.insertAt(node.right, key);
      if (child !== node.right) {
        node.right = child;
      }
    }
    this.nodes.pointer('cur', node);
    node = this.skew(node);
    node = this.split(node);
    return node;
  }

  /** A left child on its parent's level is a horizontal link pointing the wrong way: rotate right. */
  skew(node: TracedNode): TracedNode {
    const left = node.left;
    if (left === null || this.levelOf(left) !== this.levelOf(node)) {
      return node;
    }
    this.t.note(`Skew: ${left.peek()} is a left child on the level of ${node.peek()}: rotate right`);
    node.left = left.right;
    left.right = node;
    return left;
  }

  /** Two horizontal links in a row make a 4-node: rotate left and lift the middle node a level. */
  split(node: TracedNode): TracedNode {
    const right = node.right;
    if (right === null || this.levelOf(right.right) !== this.levelOf(node)) {
      return node;
    }
    this.t.note(`Split: ${node.peek()}, ${right.peek()} and ${right.right!.peek()} are on one level: `
      + `rotate left and lift ${right.peek()}`);
    node.right = right.left;
    right.left = node;
    this.level[right.id] += 1;
    right.note(`L${this.level[right.id]}`);
    return right;
  }

  /** Is the key in the tree? The search of any binary search tree; levels play no part. */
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

  /** A new leaf, on level 1 like the leaf above it: a horizontal link, so it starts red. */
  create(key: number): TracedNode {
    const node = this.nodes.create(key);
    this.level.push(1);
    this.red.push(true);
    node.note('L1');
    node.colour('red');
    return node;
  }

  /** Paint red each node on the level of its parent, and black every other, where that has changed. */
  paint(node: TracedNode | null, above: number): void {
    if (node === null) {
      return;
    }
    const red = this.level[node.id] === above;
    if (red !== this.red[node.id]) {
      this.red[node.id] = red;
      node.colour(red ? 'red' : 'black');
    }
    this.paint(node.left, this.level[node.id]);
    this.paint(node.right, this.level[node.id]);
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
  const tree = new AATree(t);
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      tree.insert(key);
    } else if (name === 'contains') {
      tree.contains(key);
    }
  }
}
