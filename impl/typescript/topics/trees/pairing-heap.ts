// A pairing heap: a min-heap as one multiway tree, tidied up by pairing the root's children when the root is removed.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * A min-heap of distinct integers as one heap-ordered tree in which a node may have any number of children.
 *
 * Two trees meld in one comparison: the root with the larger key becomes the first child of
 * the other. Insert and decrease-key are a meld each. Delete-min removes the root and must
 * meld its children back into one tree, which it does in two passes: meld them in pairs from
 * left to right, then meld the results from right to left. The tree hangs under the head H;
 * while the root is being replaced, the trees waiting to be melded hang there side by side.
 */
export class PairingHeap {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly head: TracedNode;
  private root: TracedNode | null = null;
  private readonly parent = new Map<number, TracedNode | null>(); // by node number
  private readonly byKey = new Map<number, TracedNode>(); // to find the node an operation names
  private size = 0;

  constructor(t: Tracer, nodes: TracedNodes) {
    this.t = t;
    this.nodes = nodes;
    this.head = nodes.create(0, 'H');
  }

  /** Two trees become one: the root with the larger key becomes the first child of the other. */
  meld(a: TracedNode, b: TracedNode): TracedNode {
    const aKey = a.value;
    const bKey = b.value;
    if (bKey < aKey) {
      const held = a;
      a = b;
      b = held;
    }
    a.setChildren([b, ...a.children()]);
    this.parent.set(b.id, a);
    return a;
  }

  setRoot(root: TracedNode | null): void {
    this.root = root;
    this.head.setChildren(root === null ? [] : [root]);
    this.nodes.pointer('root', root);
  }

  /** A new key is a tree of one node: meld it with the root. */
  insert(key: number): void {
    const node = this.nodes.create(key);
    this.parent.set(node.id, null);
    this.byKey.set(key, node);
    if (this.root === null) {
      this.setRoot(node);
    } else {
      this.head.setChildren([this.root, node]);
      this.setRoot(this.meld(this.root, node));
    }
    this.size += 1;
    this.t.set('size', this.size);
  }

  /** Lower a key. Unless the node is the root, cut it out with its subtree and meld that with the root. */
  decreaseKey(key: number, smaller: number): void {
    const x = this.byKey.get(key)!;
    this.byKey.delete(key);
    this.byKey.set(smaller, x);
    x.value = smaller;
    const p = this.parent.get(x.id) ?? null;
    if (p === null) {
      return; // the root only gets smaller: the order holds
    }
    this.t.note(`Cut ${smaller} from its parent ${p.peek()} and meld it with the root`);
    p.setChildren(p.children().filter((child) => child !== x));
    this.parent.set(x.id, null);
    const root = this.root!;
    this.head.setChildren([root, x]);
    this.setRoot(this.meld(root, x));
  }

  /** Remove the root, then meld its children back into one tree in two passes. */
  extractMin(): number | null {
    if (this.root === null) {
      this.t.note('The heap is empty: nothing to extract');
      return null;
    }
    const top = this.root;
    const key = top.peek();
    this.t.set('extracted', key);
    this.byKey.delete(key);
    const trees = top.children();
    top.setChildren([]);
    this.head.setChildren(trees);
    this.nodes.free(top);
    for (const tree of trees) {
      this.parent.set(tree.id, null);
    }
    this.size -= 1;
    this.t.set('size', this.size);
    if (trees.length <= 1) {
      this.setRoot(trees.length > 0 ? trees[0] : null); // nothing to pair
      return key;
    }

    // First pass, left to right: meld the first two trees, then the next two, and so on.
    this.t.note(`First pass: meld the ${trees.length} subtrees in pairs, from left to right`);
    const paired: TracedNode[] = [];
    let i = 0;
    while (i + 1 < trees.length) {
      this.nodes.pointer('a', trees[i]);
      this.nodes.pointer('b', trees[i + 1]);
      paired.push(this.meld(trees[i], trees[i + 1]));
      this.head.setChildren([...paired, ...trees.slice(i + 2)]);
      i += 2;
    }
    if (i < trees.length) {
      paired.push(trees[i]); // an odd one out waits for the second pass
    }
    this.nodes.drop('a');
    this.nodes.drop('b');

    // Second pass, right to left: meld each tree into the one built from those after it.
    this.t.note(`Second pass: meld the ${paired.length} trees into one, from right to left`);
    let whole = paired.pop()!;
    while (paired.length > 0) {
      this.nodes.pointer('a', paired[paired.length - 1]);
      this.nodes.pointer('b', whole);
      whole = this.meld(paired.pop()!, whole);
      this.head.setChildren([...paired, whole]);
    }
    this.nodes.drop('a');
    this.nodes.drop('b');
    this.setRoot(whole);
    return key;
  }

  /** The keys in the order of a walk from the root, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    const stack: TracedNode[] = this.root === null ? [] : [this.root];
    while (stack.length > 0) {
      const node = stack.pop()!;
      keys.push(node.peek());
      stack.push(...node.children().reverse());
    }
    return keys;
  }
}

type Operation = [string, ...number[]];

export function run(input: { operations: Operation[] }, t: Tracer): void {
  const nodes = t.nodes('heap', 'tree');
  const heap = new PairingHeap(t, nodes);
  for (const operation of input.operations) {
    if (operation[0] === 'insert') {
      heap.insert(operation[1]);
    } else if (operation[0] === 'extract_min') {
      heap.extractMin();
    } else if (operation[0] === 'decrease') {
      heap.decreaseKey(operation[1], operation[2]);
    }
  }
}
