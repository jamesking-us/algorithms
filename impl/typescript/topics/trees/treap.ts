// A treap: a binary search tree by key that is at the same time a heap by random priority.
import { Prng, type TracedNode, type TracedNodes, type Tracer } from '#algoviz';

const PRIORITY_BOUND = 100; // priorities are drawn below this: small enough to read beside a node

/**
 * Keys in a binary search tree in which every node also has a random priority.
 *
 * Two orders hold at once. By key it is a search tree: smaller keys to the left, larger
 * to the right. By priority it is a heap: no node has a higher priority than its parent.
 * The keys and priorities together fix the shape, whatever order the keys arrive in.
 */
export class Treap {
  private readonly t: Tracer;
  private readonly prng: Prng;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly priorities: number[] = []; // the priority of each node, by node id

  constructor(t: Tracer, prng: Prng) {
    this.t = t;
    this.prng = prng;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** Add a key as a leaf, then rotate it up while it outranks its parent. False if it was there. */
  insert(key: number): boolean {
    if (this.root === null) {
      this.root = this.create(key);
      this.nodes.pointer('root', this.root);
      return true;
    }
    // Walk down as in any binary search tree, remembering the path.
    const path: TracedNode[] = [];
    let cur: TracedNode | null = this.root;
    while (cur !== null) {
      this.nodes.pointer('cur', cur);
      const here: number = cur.value;
      if (key === here) {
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

    // The search-tree order holds. Restore the heap order: a rotation keeps the first and mends the second.
    while (path.length > 0 && this.priority(node) > this.priority(path[path.length - 1])) {
      const parent = path.pop()!;
      const side = parent.left === node ? 'right' : 'left';
      this.t.note(`${node.peek()} has priority ${this.priority(node)}, higher than ${this.priority(parent)} `
        + `of its parent ${parent.peek()}: rotate ${side} at ${parent.peek()}`);
      this.rotateUp(node, parent, path.length > 0 ? path[path.length - 1] : null);
    }
    this.nodes.drop('cur');
    return true;
  }

  /** Rotate the key's node down until it is a leaf, then cut it off. False if it was not there. */
  remove(key: number): boolean {
    if (this.root === null) {
      return false;
    }
    let parent: TracedNode | null = null;
    let node: TracedNode | null = this.root;
    while (node !== null) {
      this.nodes.pointer('cur', node);
      const here: number = node.value;
      if (key === here) {
        break;
      }
      parent = node;
      node = key < here ? node.left : node.right;
    }
    if (node === null) {
      this.nodes.drop('cur');
      return false;
    }

    // Each rotation lifts the child with the higher priority, so the heap order holds everywhere else.
    while (node.left !== null || node.right !== null) {
      const left: TracedNode | null = node.left;
      const right: TracedNode | null = node.right;
      let child: TracedNode;
      if (right === null) {
        child = left!;
        this.t.note(`Remove ${key}: lift ${child.peek()}, its only child`);
      } else if (left === null) {
        child = right;
        this.t.note(`Remove ${key}: lift ${child.peek()}, its only child`);
      } else {
        child = this.priority(left) >= this.priority(right) ? left : right;
        this.t.note(`Remove ${key}: lift ${child.peek()}, the child with the higher priority `
          + `(${this.priority(left)} on the left, ${this.priority(right)} on the right)`);
      }
      this.rotateUp(child, node, parent);
      parent = child;
    }
    if (parent === null) {
      this.root = null;
      this.nodes.pointer('root', this.root);
    } else if (parent.left === node) {
      parent.left = null;
    } else {
      parent.right = null;
    }
    this.nodes.drop('cur');
    this.nodes.free(node);
    return true;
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
      const here: number = cur.value;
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

  /** A new node with the next random priority, shown beside it. */
  create(key: number): TracedNode {
    const priority = this.prng.nextInt(PRIORITY_BOUND);
    this.priorities.push(priority);
    const node = this.nodes.create(key);
    node.note(`p=${priority}`);
    return node;
  }

  priority(node: TracedNode): number {
    return this.priorities[node.id];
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

export function run(input: { seed: number; operations: [string, number][] }, t: Tracer): void {
  const tree = new Treap(t, new Prng(input.seed));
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
