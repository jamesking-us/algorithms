// A binomial heap: a min-heap kept as a list of binomial trees, merged the way binary numbers are added.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/** The number written in base 2. */
function binary(n: number): string {
  let digits = '';
  while (n > 0) {
    digits = String(n % 2) + digits;
    n = Math.floor(n / 2);
  }
  return digits !== '' ? digits : '0';
}

/**
 * A min-heap of integers as a forest of binomial trees, at most one of each degree.
 *
 * The binomial tree B0 is one node; Bk is two copies of B(k-1), the root of one made the
 * first child of the root of the other. So Bk has 2^k nodes and its root has k children.
 * A heap of n values has a tree Bk exactly when bit k of n is 1. Every tree is heap-ordered:
 * a parent is never larger than its children. The roots hang under the heap's head, in
 * increasing degree, and each is labelled with its tree's name.
 */
export class BinomialHeap {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly label: string;
  readonly head: TracedNode;
  roots: TracedNode[] = [];
  size = 0;

  constructor(t: Tracer, nodes: TracedNodes, label: string) {
    this.t = t;
    this.nodes = nodes;
    this.label = label;
    this.head = nodes.create(0, label);
  }

  showSize(): void {
    this.t.set(`size of ${this.label}`, this.size);
    this.t.set('in binary', binary(this.size));
  }

  /** A new value is a heap of one node, B0: add it as binary numbers are added, carrying. */
  insert(key: number): void {
    const node = this.nodes.create(key);
    node.note('B0');
    this.union([node], null);
    this.size += 1;
    this.showSize();
  }

  /** The root with the smallest key: the minimum is always a root. */
  minimum(): TracedNode | null {
    let best: TracedNode | null = null;
    let bestKey = 0;
    for (const root of this.roots) {
      const key = root.value;
      if (best === null || key < bestKey) {
        best = root;
        bestKey = key;
        this.nodes.pointer('min', best);
      }
    }
    return best;
  }

  /** Remove the smallest root. Its children, youngest first, form a heap of their own: add it back. */
  extractMin(): number | null {
    if (this.roots.length === 0) {
      this.t.note('The heap is empty: nothing to extract');
      return null;
    }
    const best = this.minimum()!;
    const key = best.peek();
    this.t.set('extracted', key);
    this.roots.splice(this.roots.indexOf(best), 1);
    this.head.setChildren(this.roots);
    // The children of a Bk root are B(k-1), ..., B0: reversed, they are a heap in increasing degree.
    const children = best.children();
    children.reverse();
    const rest = this.nodes.create(0, "H'");
    best.setChildren([]);
    rest.setChildren(children);
    children.forEach((child, k) => {
      child.note(`B${k}`);
    });
    this.nodes.free(best);
    this.size -= 1;
    this.union(children, rest);
    this.showSize();
    return key;
  }

  /** Take in the trees of another heap: merge the two root lists by degree, then link equal pairs. */
  union(others: readonly TracedNode[], otherHead: TracedNode | null): void {
    const merged: TracedNode[] = [];
    let i = 0;
    let j = 0;
    while (i < this.roots.length || j < others.length) {
      if (j === others.length || (i < this.roots.length
        && this.roots[i].childCount() <= others[j].childCount())) {
        merged.push(this.roots[i]);
        i += 1;
      } else {
        merged.push(others[j]);
        j += 1;
      }
    }
    this.roots = merged;
    this.head.setChildren(this.roots);
    if (otherHead !== null) {
      this.nodes.free(otherHead);
    }

    // Now each degree occurs at most twice, or three times when a carry arrives. Walk the
    // list, and wherever two neighbours have the same degree, link them into one tree of
    // the next degree: that tree is the carry.
    i = 0;
    while (i + 1 < this.roots.length) {
      const x = this.roots[i];
      const after = this.roots[i + 1];
      this.nodes.pointer('x', x);
      const degree = x.childCount();
      if (degree !== after.childCount()) {
        i += 1; // a single tree of this degree: the bit is 1, no carry
      } else if (i + 2 < this.roots.length && this.roots[i + 2].childCount() === degree) {
        i += 1; // three of this degree: keep the first, link the other two
      } else {
        const xKey = x.value;
        const afterKey = after.value;
        if (xKey <= afterKey) {
          this.link(after, x);
          this.roots.splice(i + 1, 1);
        } else {
          this.link(x, after);
          this.roots.splice(i, 1);
        }
        this.head.setChildren(this.roots);
      }
    }
    this.nodes.drop('x');
  }

  /** Two trees Bk become one B(k+1): the root with the larger key becomes the first child of the other. */
  link(child: TracedNode, root: TracedNode): void {
    const degree = root.childCount();
    this.t.note(`Two B${degree} trees: link them into one B${degree + 1}, with the smaller key on top`);
    root.setChildren([child, ...root.children()]);
    child.note('');
    root.note(`B${root.childCount()}`);
  }
}

type Operation = [string, ...number[]];

interface Input {
  first: number[];
  second?: number[];
  operations: Operation[];
}

export function run(input: Input, t: Tracer): void {
  const nodes = t.nodes('heap', 'tree');
  const two = input.second !== undefined;
  const heap = new BinomialHeap(t, nodes, two ? 'H1' : 'H');
  for (const key of input.first) {
    heap.insert(key);
  }
  let other: BinomialHeap | null = null;
  if (input.second !== undefined) {
    other = new BinomialHeap(t, nodes, 'H2');
    for (const key of input.second) {
      other.insert(key);
    }
  }
  for (const operation of input.operations) {
    if (operation[0] === 'insert') {
      heap.insert(operation[1]);
    } else if (operation[0] === 'extract_min') {
      heap.extractMin();
    } else if (operation[0] === 'union' && other !== null) {
      t.note(`Union: ${other.size} values join ${heap.size}, as ${binary(other.size)} + ${binary(heap.size)} in binary`);
      heap.union(other.roots, other.head);
      heap.size += other.size;
      heap.showSize();
    }
  }
}
