// A Cartesian tree: a heap by value whose in-order walk gives back the array, built in O(n) with a stack.
import type { TracedArray, TracedNode, TracedNodes, TracedStack, Tracer } from '#algoviz';

/**
 * The Cartesian tree of an array of integers.
 *
 * The root holds the smallest value. The values to its left in the array form its left
 * subtree and those to its right its right subtree, built the same way. So the tree is a
 * min-heap by value and, by position, a search tree: an in-order walk reads the array.
 * Node i stands for position i (nodes are created in order, so a node's id is its position).
 */
export class CartesianTree {
  private readonly t: Tracer;
  private readonly values: TracedArray;
  private readonly nodes: TracedNodes;
  private readonly stack: TracedStack<number>;
  private readonly at: TracedNode[] = []; // the node for each position
  private root: TracedNode | null = null;
  private marked: TracedNode[] = []; // nodes the last query marked

  constructor(t: Tracer, values: readonly number[]) {
    this.t = t;
    this.values = t.array('values', values);
    this.nodes = t.nodes('tree', 'tree');
    this.stack = t.stack('stack');
    t.legend('frontier', 'On the stack');
    this.build();
  }

  /** Add the values from left to right. The stack holds the right spine: the nodes that can still gain a right child. */
  private build(): void {
    for (let i = 0; i < this.values.size(); i++) {
      this.values.pointer('i', i);
      const node = this.nodes.create(this.values.get(i));
      this.at.push(node);
      // Every spine node with a larger value belongs below the new node: pop them.
      let last = -1; // the last position popped: the top of the new node's left subtree
      while (!this.stack.empty() && this.values.less(i, this.stack.top())) {
        last = this.stack.pop();
        this.at[last].mark('done'); // off the spine: its subtree is final
      }
      if (this.stack.empty()) {
        this.root = node; // smaller than everything so far
        this.nodes.pointer('root', node);
      } else {
        this.at[this.stack.top()].right = node;
      }
      if (last >= 0) {
        node.left = this.at[last];
      }
      this.stack.push(i);
      node.mark('frontier');
    }
    this.values.pointer('i', -1);
    this.t.note('Every value is in. The nodes left on the stack are the right spine, from the root down');
    while (!this.stack.empty()) {
      const position = this.stack.pop();
      this.at[position].mark('done');
    }
  }

  /** The minimum of values[lo..hi]. It is the first node on the way down from the root whose position lies in the range. */
  rangeMin(lo: number, hi: number): number {
    for (const node of this.marked) {
      node.mark('done');
    }
    this.marked = [];
    this.values.range('query', lo, hi);
    let node = this.root!;
    let position = node.id;
    while (position < lo || position > hi) {
      this.nodes.pointer('cur', node);
      node.mark('rejected');
      this.marked.push(node);
      node = (position < lo ? node.right : node.left)!; // the whole range lies on one side
      position = node.id;
    }
    this.nodes.pointer('cur', node);
    const smallest = node.value;
    node.mark('path');
    this.marked.push(node);
    this.t.set('min', smallest);
    this.nodes.drop('cur');
    return smallest;
  }

  /** The values read by an in-order walk, untraced. */
  inOrder(): number[] {
    const found: number[] = [];
    const stack: TracedNode[] = [];
    let node = this.root;
    while (stack.length > 0 || node !== null) {
      while (node !== null) {
        stack.push(node);
        node = node.left;
      }
      const top = stack.pop()!;
      found.push(top.peek());
      node = top.right;
    }
    return found;
  }
}

export function run(input: { values: number[]; queries: [number, number][] }, t: Tracer): void {
  const tree = new CartesianTree(t, input.values);
  for (const [lo, hi] of input.queries) {
    tree.rangeMin(lo, hi);
  }
}
