// A scapegoat tree: a binary search tree that rebuilds a whole subtree, perfectly balanced, when a key lands too deep.
import type { TracedArray, TracedNode, TracedNodes, Tracer } from '#algoviz';

/** The largest h with 1.5^h <= size: no key may be deeper than this. Worked in whole numbers, as 3^h <= size * 2^h. */
function depthLimit(size: number): number {
  let h = 0;
  let threes = 1;
  let twos = 1;
  while (threes * 3 <= size * twos * 2) {
    threes *= 3;
    twos *= 2;
    h += 1;
  }
  return h;
}

/**
 * Keys in a binary search tree that stores nothing in its nodes but the keys.
 *
 * With alpha = 2/3, a node is unbalanced when one of its children holds more than 2/3 of
 * the keys under it. Inserting walks down as in any search tree. If the new key ends deeper
 * than log base 3/2 of the number of keys, some node on the way down must be unbalanced:
 * walking back up and counting subtree sizes finds one, the scapegoat, and its whole
 * subtree is rebuilt perfectly balanced. Laid out in order, the keys of the subtree fill
 * the array below the tree; the middle one becomes the top and each half is rebuilt the
 * same way.
 */
export class ScapegoatTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly order: TracedArray;
  private readonly capacity: number;
  private root: TracedNode | null = null;
  private size = 0;

  constructor(t: Tracer, capacity: number) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
    this.order = t.array('keys', new Array<number>(capacity).fill(0));
    this.order.extent(0, capacity);
    this.capacity = capacity;
  }

  /** Is the key in the tree? The search of any binary search tree. */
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

  /** Add a key as a new leaf; if it is too deep, rebuild the subtree of a scapegoat above it. False if it was there. */
  insert(key: number): boolean {
    if (this.root === null) {
      this.root = this.nodes.create(key);
      this.nodes.pointer('root', this.root);
      this.size = 1;
      this.t.set('size', this.size);
      return true;
    }
    const path: TracedNode[] = [];
    let node: TracedNode | null = null;
    let cur: TracedNode = this.root;
    while (node === null) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (key === here) {
        this.nodes.drop('cur');
        return false;
      }
      path.push(cur);
      if (key < here) {
        if (cur.left === null) {
          node = this.nodes.create(key);
          cur.left = node;
        }
        cur = cur.left!;
      } else {
        if (cur.right === null) {
          node = this.nodes.create(key);
          cur.right = node;
        }
        cur = cur.right!;
      }
    }
    this.nodes.drop('cur');
    this.size += 1;
    const depth = path.length;
    const limit = depthLimit(this.size);
    this.t.set('size', this.size);
    this.t.set('depth', depth);
    this.t.set('depth limit', limit);
    if (depth > limit) {
      this.t.note(`${key} is at depth ${depth}, deeper than ${limit}, the limit for ${this.size} keys: find a scapegoat`);
      this.findScapegoat(node, path);
    }
    return true;
  }

  /** Walk up from the new node, counting subtree sizes, to the first node with a child of more than 2/3 of its size. */
  findScapegoat(node: TracedNode, path: TracedNode[]): void {
    let child = node;
    let childSize = 1;
    let k = path.length - 1;
    while (k >= 0) {
      const parent = path[k];
      const sibling = parent.left === child ? parent.right : parent.left;
      const parentSize = childSize + this.count(sibling) + 1;
      parent.note(`n=${parentSize}`);
      if (3 * childSize > 2 * parentSize) {
        this.t.note(`${parent.peek()} is the scapegoat: ${childSize} of the ${parentSize} keys under it `
          + 'are on one side, more than 2/3');
        parent.mark('pivot');
        const above = k > 0 ? path[k - 1] : null;
        this.rebuild(parent, above, parentSize);
        for (const passed of path.slice(k)) {
          passed.note('');
        }
        return;
      }
      child = parent;
      childSize = parentSize;
      k -= 1;
    }
  }

  /** The number of keys in a subtree, untraced: a real scapegoat tree counts them by walking it. */
  count(node: TracedNode | null): number {
    if (node === null) {
      return 0;
    }
    return 1 + this.count(node.left) + this.count(node.right);
  }

  /** Take the subtree under `top` apart into a row of keys in order, then build it again, perfectly balanced. */
  rebuild(top: TracedNode, above: TracedNode | null, size: number): void {
    const onLeft = above !== null && above.left === top;
    if (above !== null) {
      if (onLeft) {
        above.left = null;
      } else {
        above.right = null;
      }
    }
    const flat: TracedNode[] = [];
    this.flatten(top, flat);
    const newTop = this.build(flat, 0, size - 1);
    this.order.range('part', 1, 0);
    top.mark('idle');
    if (above === null) {
      this.root = newTop;
      this.nodes.pointer('root', this.root);
    } else if (onLeft) {
      above.left = newTop;
    } else {
      above.right = newTop;
    }
    this.order.extent(0, this.capacity);
  }

  /** An in-order walk that writes each key into the array and unlinks its node. */
  flatten(node: TracedNode, flat: TracedNode[]): void {
    const left = node.left;
    const right = node.right;
    if (left !== null) {
      node.left = null;
      this.flatten(left, flat);
    }
    this.order.set(flat.length, node.peek());
    flat.push(node);
    if (right !== null) {
      node.right = null;
      this.flatten(right, flat);
    }
  }

  /** The middle key of flat[lo..hi] on top, and each half built the same way below it. */
  build(flat: TracedNode[], lo: number, hi: number): TracedNode | null {
    if (lo > hi) {
      return null;
    }
    this.order.range('part', lo, hi);
    const mid = Math.floor((lo + hi) / 2);
    const node = flat[mid];
    const left = this.build(flat, lo, mid - 1);
    if (left !== null) {
      node.left = left;
    }
    const right = this.build(flat, mid + 1, hi);
    if (right !== null) {
      node.right = right;
    }
    return node;
  }

  /** The number of levels, untraced. */
  height(): number {
    const measure = (node: TracedNode | null): number =>
      node === null ? 0 : 1 + Math.max(measure(node.left), measure(node.right));
    return measure(this.root);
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
  t.legend('pivot', 'Scapegoat');
  const inserts = input.operations.filter(([name]) => name === 'insert').length;
  const tree = new ScapegoatTree(t, Math.max(1, inserts));
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      tree.insert(key);
    } else if (name === 'contains') {
      tree.contains(key);
    }
  }
}
