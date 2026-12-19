// A Fibonacci heap: a lazy min-heap that tidies up only when the minimum is taken out.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * A min-heap of distinct integers as a list of heap-ordered trees, the root list.
 *
 * Insert only adds a one-node tree to the root list. Extract-min does the postponed work:
 * it consolidates the roots until no two have the same degree. Decrease-key cuts a node
 * that has become smaller than its parent and makes it a root; a parent that loses a
 * second child is cut as well, which keeps every tree bushy. A node that has lost one child
 * is marked, and drawn black.
 */
export class FibonacciHeap {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly head: TracedNode;
  private roots: TracedNode[] = [];
  private min: TracedNode | null = null;
  private readonly parent = new Map<number, TracedNode | null>(); // by node number
  private readonly marked = new Map<number, boolean>();
  private readonly byKey = new Map<number, TracedNode>(); // to find the node an operation names
  private size = 0;

  constructor(t: Tracer, nodes: TracedNodes) {
    this.t = t;
    this.nodes = nodes;
    this.head = nodes.create(0, 'H');
  }

  showSize(): void {
    this.t.set('size', this.size);
    this.t.set('roots', this.roots.length);
  }

  /** Add a one-node tree to the root list, and nothing more. */
  insert(key: number): void {
    const x = this.nodes.create(key);
    this.parent.set(x.id, null);
    this.marked.set(x.id, false);
    this.byKey.set(key, x);
    this.roots.push(x);
    this.head.setChildren(this.roots);
    if (this.min === null) {
      this.setMin(x);
    } else {
      const xKey = x.value;
      const minKey = this.min.value;
      if (xKey < minKey) {
        this.setMin(x);
      }
    }
    this.size += 1;
    this.showSize();
  }

  setMin(x: TracedNode | null): void {
    this.min = x;
    this.nodes.pointer('min', x);
  }

  /** Take out the minimum root, make its children roots, then consolidate. */
  extractMin(): number | null {
    const z = this.min;
    if (z === null) {
      this.t.note('The heap is empty: nothing to extract');
      return null;
    }
    const key = z.peek();
    this.t.set('extracted', key);
    this.byKey.delete(key);
    const children = z.children();
    z.setChildren([]);
    for (const child of children) {
      this.parent.set(child.id, null);
      this.unmark(child);
    }
    const at = this.roots.indexOf(z);
    this.roots.splice(at, 1, ...children);
    this.head.setChildren(this.roots);
    this.nodes.free(z);
    this.size -= 1;
    if (this.roots.length > 0) {
      this.consolidate();
    } else {
      this.setMin(null);
    }
    this.showSize();
    return key;
  }

  /** Link roots of equal degree until every degree occurs once. A[d] is the root of degree d seen so far. */
  consolidate(): void {
    this.t.note('Consolidate: link roots of the same degree until no two are left');
    const table: (TracedNode | null)[] = [];
    for (const w of [...this.roots]) {
      this.nodes.pointer('w', w);
      let x = w;
      let d = x.childCount();
      while (d < table.length && table[d] !== null) {
        let y = table[d]!;
        const xKey = x.value;
        const yKey = y.value;
        if (yKey < xKey) {
          const held = x;
          x = y;
          y = held;
        }
        this.link(y, x);
        table[d] = null;
        this.nodes.drop(`A[${d}]`);
        d += 1;
      }
      while (table.length <= d) {
        table.push(null);
      }
      table[d] = x;
      this.nodes.pointer(`A[${d}]`, x);
    }
    this.nodes.drop('w');
    for (let d = 0; d < table.length; d++) {
      if (table[d] !== null) {
        this.nodes.drop(`A[${d}]`);
      }
    }
    // The new minimum is one of the few roots left.
    let best = this.roots[0];
    let bestKey = best.value;
    for (const root of this.roots.slice(1)) {
      const key = root.value;
      if (key < bestKey) {
        best = root;
        bestKey = key;
      }
    }
    this.setMin(best);
  }

  /** Root y, with the larger key, becomes the last child of root x. */
  link(y: TracedNode, x: TracedNode): void {
    this.roots.splice(this.roots.indexOf(y), 1);
    x.setChildren([...x.children(), y]);
    this.head.setChildren(this.roots);
    this.parent.set(y.id, x);
    this.unmark(y);
  }

  /** Lower a key. If it is now smaller than its parent's, cut it off and make it a root. */
  decreaseKey(key: number, smaller: number): void {
    const x = this.byKey.get(key)!;
    this.byKey.delete(key);
    this.byKey.set(smaller, x);
    x.value = smaller;
    const p = this.parent.get(x.id) ?? null;
    if (p !== null) {
      const parentKey = p.value;
      if (smaller < parentKey) {
        this.t.note(`${smaller} is now smaller than its parent ${parentKey}: cut it off`);
        this.cut(x, p);
        this.cascadingCut(p);
      } else {
        this.t.note(`${smaller} is not smaller than its parent ${parentKey}: the order holds, nothing moves`);
      }
    }
    const minKey = this.min!.value;
    if (smaller < minKey) {
      this.setMin(x);
    }
    this.showSize();
  }

  /** Move x, with its subtree, from under p to the root list. */
  cut(x: TracedNode, p: TracedNode): void {
    p.setChildren(p.children().filter((child) => child !== x));
    this.roots.push(x);
    this.head.setChildren(this.roots);
    this.parent.set(x.id, null);
    this.unmark(x);
  }

  /** y has just lost a child. The first time, mark it; the second time, cut it too and go up. */
  cascadingCut(y: TracedNode): void {
    const z = this.parent.get(y.id) ?? null;
    if (z === null) {
      return; // a root may lose any number of children
    }
    if (!this.marked.get(y.id)) {
      this.marked.set(y.id, true);
      y.colour('black');
      this.t.note(`${y.peek()} has lost a child: mark it`);
    } else {
      this.t.note(`${y.peek()} was marked and has lost a second child: cut it too`);
      this.cut(y, z);
      this.cascadingCut(z);
    }
  }

  unmark(x: TracedNode): void {
    if (this.marked.get(x.id)) {
      this.marked.set(x.id, false);
      x.colour('');
    }
  }
}

type Operation = [string, ...number[]];

export function run(input: { operations: Operation[] }, t: Tracer): void {
  const nodes = t.nodes('heap', 'tree');
  const heap = new FibonacciHeap(t, nodes);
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
