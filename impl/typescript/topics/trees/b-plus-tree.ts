// A B+ tree: every key lives in a leaf, the nodes above only steer, and the leaves are linked in order.
import type { TracedList, TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * Keys in a B+ tree of a given order: the most children an internal node may have.
 *
 * A leaf holds at most `order - 1` keys and a link to the next leaf on its right. An
 * internal node holds at most `order - 1` separators and one more child than separators:
 * child `i` holds the keys from separator `i - 1` up to, but not including, separator `i`.
 * Every key is in a leaf, and every leaf is at the same depth.
 */
export class BPlusTree {
  private readonly t: Tracer;
  private readonly order: number;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly scanned: TracedNode[] = []; // leaves still marked by the last range scan

  constructor(t: Tracer, order: number) {
    this.t = t;
    this.order = order;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** The child of an internal node to follow for `key`: one past the last separator that is not greater. */
  childFor(node: TracedNode, key: number): number {
    let i = 0;
    while (i < node.keyCount() && key >= node.key(i)) {
      i += 1;
    }
    return i;
  }

  /** The position in a leaf of the first key that is not less than `key`. */
  position(leaf: TracedNode, key: number): number {
    let i = 0;
    while (i < leaf.keyCount() && leaf.key(i) < key) {
      i += 1;
    }
    return i;
  }

  /** Is the key in the tree? The search always goes down to a leaf. */
  contains(key: number): boolean {
    this.clearScan();
    if (this.root === null) {
      return false;
    }
    let node = this.root;
    this.nodes.pointer('cur', node);
    while (node.childCount() > 0) {
      const i = this.childFor(node, key);
      if (i > 0 && node.peekKey(i - 1) === key) {
        this.t.note(`${key} is here only as a signpost: if the key is stored, it is in a leaf below, to the right`);
      }
      node = node.childAt(i);
      this.nodes.pointer('cur', node);
    }
    const i = this.position(node, key);
    const found = i < node.keyCount() && node.peekKey(i) === key;
    this.nodes.drop('cur');
    return found;
  }

  /** Add a key to the leaf where it belongs, then split any node left too full. False if it was there. */
  insert(key: number): boolean {
    this.clearScan();
    if (this.root === null) {
      this.root = this.nodes.createKeys([key]);
      this.nodes.pointer('root', this.root);
      return true;
    }
    // Walk down to a leaf, remembering each node passed and the child taken from it.
    const path: TracedNode[] = [];
    const slots: number[] = [];
    let node = this.root;
    this.nodes.pointer('cur', node);
    while (node.childCount() > 0) {
      const i = this.childFor(node, key);
      path.push(node);
      slots.push(i);
      node = node.childAt(i);
      this.nodes.pointer('cur', node);
    }
    const i = this.position(node, key);
    if (i < node.keyCount() && node.peekKey(i) === key) {
      this.nodes.drop('cur');
      return false;
    }
    const keys = node.keys();
    keys.splice(i, 0, key);
    node.setKeys(keys);
    this.nodes.drop('cur');

    // A node with `order` keys has one too many. Splitting it adds a separator to the node above.
    if (node.keyCount() === this.order) {
      node = this.splitLeaf(node, path, slots);
      while (node.keyCount() === this.order) {
        node = this.splitInternal(node, path, slots);
      }
    }
    return true;
  }

  /** Move the upper half of a leaf to a new leaf and COPY its first key up. Returns the node above. */
  splitLeaf(leaf: TracedNode, path: TracedNode[], slots: number[]): TracedNode {
    const keys = leaf.keys();
    const middle = Math.floor(this.order / 2);
    this.t.note(`${this.order} keys are one too many for a leaf: ${keys[middle]} and the keys after it move to a new leaf, `
      + `and a copy of ${keys[middle]} goes up as the separator`);
    const right = this.nodes.createKeys(keys.slice(middle));
    const above = this.addAbove(leaf, keys[middle], right, path, slots);
    if (leaf.next !== null) {
      right.next = leaf.next;
    }
    leaf.next = right; // the new leaf takes its place in the chain
    leaf.setKeys(keys.slice(0, middle));
    return above;
  }

  /** MOVE the middle separator of an internal node up and those after it to a new node. Returns the node above. */
  splitInternal(node: TracedNode, path: TracedNode[], slots: number[]): TracedNode {
    const keys = node.keys();
    const children = node.children();
    const middle = Math.floor(this.order / 2);
    this.t.note(`${this.order} separators are one too many: ${keys[middle]} moves up, `
      + 'and the separators after it move to a new node');
    const right = this.nodes.createKeys(keys.slice(middle + 1));
    const above = this.addAbove(node, keys[middle], right, path, slots);
    right.setChildren(children.slice(middle + 1));
    node.setChildren(children.slice(0, middle + 1));
    node.setKeys(keys.slice(0, middle));
    return above;
  }

  /** Put `separator` and the new node `right` into the parent of `node`, just after it. Returns the parent. */
  addAbove(node: TracedNode, separator: number, right: TracedNode, path: TracedNode[], slots: number[]): TracedNode {
    if (path.length === 0) {
      // The root itself was split: the tree grows a level, at the top.
      const above = this.nodes.createKeys([separator]);
      above.setChildren([node, right]);
      this.root = above;
      this.nodes.pointer('root', this.root);
      return above;
    }
    const above = path.pop()!;
    const slot = slots.pop()!;
    const aboveKeys = above.keys();
    aboveKeys.splice(slot, 0, separator);
    above.setKeys(aboveKeys);
    const aboveChildren = above.children();
    aboveChildren.splice(slot + 1, 0, right);
    above.setChildren(aboveChildren);
    return above;
  }

  /** Append every key from `low` to `high` inclusive to `found`, in increasing order. */
  rangeScan(low: number, high: number, found: TracedList<number>): void {
    this.clearScan();
    if (this.root === null) {
      return;
    }
    this.t.note(`Keys from ${low} to ${high}: walk down once, to the leaf where ${low} would be`);
    let leaf = this.root;
    this.nodes.pointer('cur', leaf);
    while (leaf.childCount() > 0) {
      leaf = leaf.childAt(this.childFor(leaf, low));
      this.nodes.pointer('cur', leaf);
    }
    this.t.note(`Now read along the leaves, following their links, until a key is greater than ${high}`);
    let past = false;
    while (true) {
      let i = 0;
      while (i < leaf.keyCount() && !past) {
        const key = leaf.key(i);
        if (key > high) {
          past = true;
        } else if (key >= low) {
          found.append(key);
        }
        i += 1;
      }
      leaf.mark('visited');
      this.scanned.push(leaf);
      const next = leaf.next;
      if (past || next === null) {
        break;
      }
      leaf = next;
      this.nodes.pointer('cur', leaf);
    }
    this.nodes.drop('cur');
  }

  /** Remove the marks the last range scan left on the leaves it read. */
  clearScan(): void {
    for (const leaf of this.scanned) {
      leaf.mark('idle');
    }
    this.scanned.length = 0;
  }

  /** The leftmost leaf, untraced. */
  firstLeaf(): TracedNode | null {
    let node = this.root;
    while (node !== null && node.childCount() > 0) {
      node = node.childAt(0);
    }
    return node;
  }

  /** The keys in increasing order, read along the chain of leaves, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    let leaf = this.firstLeaf();
    while (leaf !== null) {
      keys.push(...leaf.keys());
      leaf = leaf.next;
    }
    return keys;
  }
}

type Operation = [string, ...number[]];

export function run(input: { order: number; operations: Operation[] }, t: Tracer): void {
  const tree = new BPlusTree(t, input.order);
  t.set('order', input.order);
  for (const operation of input.operations) {
    const name = operation[0];
    if (name === 'insert') {
      tree.insert(operation[1]);
    } else if (name === 'contains') {
      tree.contains(operation[1]);
    } else if (name === 'range') {
      const found = t.list(`keys ${operation[1]}..${operation[2]}`);
      tree.rangeScan(operation[1], operation[2], found);
    }
  }
}
