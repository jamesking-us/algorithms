// A 2-3 tree: a search tree of 2-nodes and 3-nodes whose leaves are all at the same depth.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * Keys in a 2-3 tree.
 *
 * A 2-node holds one key and, unless it is a leaf, two children; a 3-node holds two keys
 * and three children. Child i holds the keys between key i - 1 and key i. A new key goes
 * into a leaf. A leaf that then holds three keys is a 4-node, which is not allowed: it
 * splits into two 2-nodes and pushes its middle key up into its parent, which may split in
 * turn. Only a split of the root makes the tree taller, by one level at the top.
 */
export class TwoThreeTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private height = 0;

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** The position in `node` of the first key that is not less than `key`: which child to follow. */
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

  /** Add a key to the leaf where its search ends, then split any 4-node on the way back up. False if it was there. */
  insert(key: number): boolean {
    if (this.root === null) {
      this.root = this.nodes.createKeys([key]);
      this.nodes.pointer('root', this.root);
      this.grow();
      return true;
    }
    // Walk down to a leaf, remembering the nodes passed.
    const path: TracedNode[] = [];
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
      node = node.childAt(i);
    }
    const keys = node.keys();
    keys.splice(i, 0, key);
    node.setKeys(keys);
    this.nodes.drop('cur');

    while (node.keyCount() === 3) {
      node = this.split(node, path);
    }
    return true;
  }

  /** Split the 4-node `node` into two 2-nodes and push its middle key up. Returns the node above. */
  split(node: TracedNode, path: TracedNode[]): TracedNode {
    const [small, middle, large] = node.keys();
    const children = node.children();
    this.t.note(`[${small}, ${middle}, ${large}] is a 4-node: push ${middle} up, keep ${small} and ${large} as two 2-nodes`);
    const right = this.nodes.createKeys([large]);
    let above: TracedNode;
    if (path.length === 0) {
      // The root itself split: a new root above it, and every leaf is one level deeper.
      above = this.nodes.createKeys([middle]);
      above.setChildren([node, right]);
      this.root = above;
      this.nodes.pointer('root', this.root);
      this.grow();
    } else {
      above = path.pop()!;
      const slot = above.children().indexOf(node);
      const aboveKeys = above.keys();
      aboveKeys.splice(slot, 0, middle);
      above.setKeys(aboveKeys);
      const aboveChildren = above.children();
      aboveChildren.splice(slot + 1, 0, right);
      above.setChildren(aboveChildren);
    }
    if (children.length > 0) {
      right.setChildren(children.slice(2));
      node.setChildren(children.slice(0, 2));
    }
    node.setKeys([small]);
    return above;
  }

  grow(): void {
    this.height += 1;
    this.t.set('height', this.height);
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

export function run(input: { operations: [string, number][] }, t: Tracer): void {
  const tree = new TwoThreeTree(t);
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      tree.insert(key);
    } else if (name === 'contains') {
      tree.contains(key);
    }
  }
}
