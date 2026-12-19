// A B-tree: a search tree whose nodes hold several keys, kept shallow by splitting full nodes.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * Keys in a B-tree of a given order: the most children a node may have.
 *
 * A node holds at most `order - 1` keys in increasing order. A node that is not a leaf
 * has one more child than it has keys: child `i` holds the keys that lie between key
 * `i - 1` and key `i`. Every leaf is at the same depth.
 */
export class BTree {
  private readonly t: Tracer;
  private readonly order: number;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;

  constructor(t: Tracer, order: number) {
    this.t = t;
    this.order = order;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** The position in `node` of the first key that is not less than `key`. */
  find(node: TracedNode, key: number): number {
    let i = 0;
    while (i < node.keyCount() && node.key(i) < key) {
      i += 1;
    }
    return i;
  }

  /** Is the key in the tree? One node on each level is read. */
  contains(key: number): boolean {
    let node = this.root;
    let found = false;
    while (node !== null && !found) {
      this.nodes.pointer('cur', node);
      const i = this.find(node, key);
      if (i < node.keyCount() && node.peekKey(i) === key) {
        found = true;
      } else if (node.childCount() === 0) {
        node = null;
      } else {
        node = node.childAt(i);
      }
    }
    this.nodes.drop('cur');
    return found;
  }

  /** Add a key to the leaf where it belongs, then split any node left too full. False if it was there. */
  insert(key: number): boolean {
    if (this.root === null) {
      this.root = this.nodes.createKeys([key]);
      this.nodes.pointer('root', this.root);
      return true;
    }
    // Walk down to a leaf, remembering each node passed and the child taken from it.
    const path: TracedNode[] = [];
    const slots: number[] = [];
    let node = this.root;
    let i: number;
    while (true) {
      this.nodes.pointer('cur', node);
      i = this.find(node, key);
      if (i < node.keyCount() && node.peekKey(i) === key) {
        this.nodes.drop('cur');
        return false;
      }
      if (node.childCount() === 0) {
        break;
      }
      path.push(node);
      slots.push(i);
      node = node.childAt(i);
    }
    const keys = node.keys();
    keys.splice(i, 0, key);
    node.setKeys(keys);
    this.nodes.drop('cur');

    // A node with `order` keys has one too many: split it, which may fill the node above.
    while (node.keyCount() === this.order) {
      node = this.split(node, path, slots);
    }
    return true;
  }

  /** Move the middle key of `node` up and the keys after it to a new node. Returns the node above. */
  split(node: TracedNode, path: TracedNode[], slots: number[]): TracedNode {
    const keys = node.keys();
    const children = node.children();
    const middle = Math.floor((this.order - 1) / 2);
    this.t.note(`${this.order} keys are one too many: move ${keys[middle]} up and split the rest around it`);
    const right = this.nodes.createKeys(keys.slice(middle + 1));
    let above: TracedNode;
    if (path.length === 0) {
      // The root itself was split: the tree grows a level, at the top.
      above = this.nodes.createKeys([keys[middle]]);
      above.setChildren([node, right]);
      this.root = above;
      this.nodes.pointer('root', this.root);
    } else {
      above = path.pop()!;
      const slot = slots.pop()!;
      const aboveKeys = above.keys();
      aboveKeys.splice(slot, 0, keys[middle]);
      above.setKeys(aboveKeys);
      const aboveChildren = above.children();
      aboveChildren.splice(slot + 1, 0, right);
      above.setChildren(aboveChildren);
    }
    if (children.length > 0) {
      right.setChildren(children.slice(middle + 1));
      node.setChildren(children.slice(0, middle + 1));
    }
    node.setKeys(keys.slice(0, middle));
    return above;
  }

  /** The keys in increasing order, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    const walk = (node: TracedNode): void => {
      for (let i = 0; i < node.keyCount(); i++) {
        if (node.childCount() > 0) {
          walk(node.childAt(i));
        }
        keys.push(node.peekKey(i));
      }
      if (node.childCount() > 0) {
        walk(node.childAt(node.keyCount()));
      }
    };
    if (this.root !== null) {
      walk(this.root);
    }
    return keys;
  }
}

export function run(input: { order: number; operations: [string, number][] }, t: Tracer): void {
  const tree = new BTree(t, input.order);
  t.set('order', input.order);
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      tree.insert(key);
    } else if (name === 'contains') {
      tree.contains(key);
    }
  }
}
