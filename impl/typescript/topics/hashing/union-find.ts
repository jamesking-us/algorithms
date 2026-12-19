// Disjoint sets (union-find): a forest in which each tree is one set, named by its root.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

export class UnionFind {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly bySize: boolean;
  private readonly compress: boolean;
  private readonly elements: TracedNode[];
  private readonly sizes: number[]; // elements in the tree under each root; stale for other nodes

  /** Elements 0..count-1, each alone in its own set. The flags switch the optimisations. */
  constructor(t: Tracer, count: number, bySize: boolean = true, compress: boolean = true) {
    this.t = t;
    this.nodes = t.nodes('sets', 'tree');
    this.bySize = bySize;
    this.compress = compress;
    this.elements = [];
    for (let x = 0; x < count; x++) {
      this.elements.push(this.nodes.create(x));
    }
    this.sizes = new Array<number>(count).fill(1);
  }

  /** The root of the tree that holds x. Two elements are in one set if their roots match. */
  find(x: number): number {
    let cur = this.elements[x];
    this.nodes.pointer('cur', cur);
    while (cur.parent !== null) {
      cur = cur.parent;
      this.nodes.pointer('cur', cur);
    }
    const root = cur;
    if (this.compress) {
      // Path compression: point every node that was passed straight at the root.
      let node = this.elements[x];
      while (node !== root && node.parent !== root) {
        const above = node.parent!;
        node.parent = root;
        node = above;
      }
    }
    this.nodes.drop('cur');
    return root.peek();
  }

  /** Merge the sets that hold a and b. Returns false if they were already one set. */
  union(a: number, b: number): boolean {
    const rootA = this.find(a);
    const rootB = this.find(b);
    if (rootA === rootB) {
      this.t.note(`${a} and ${b} have the same root: they are already in one set`);
      return false;
    }
    let small = rootA; // without union by size, a's tree always goes under b's
    let large = rootB;
    if (this.bySize) {
      if (this.sizes[rootA] > this.sizes[rootB]) {
        small = rootB;
        large = rootA;
      }
      this.t.note(`Union by size: root ${small} (size ${this.sizes[small]}) goes under root ${large} (size ${this.sizes[large]})`);
    }
    this.elements[small].parent = this.elements[large];
    this.sizes[large] += this.sizes[small];
    return true;
  }

  /** Each element's parent, or null for a root, untraced. */
  parents(): (number | null)[] {
    return this.elements.map((node) => (node.parent === null ? null : node.parent.peek()));
  }

  /** The number of elements in the tree under a root, untraced. */
  sizeOf(root: number): number {
    return this.sizes[root];
  }
}

interface Input {
  size: number;
  union_by_size: boolean;
  path_compression: boolean;
  operations: [string, ...number[]][];
}

export function run(input: Input, t: Tracer): void {
  const sets = new UnionFind(t, input.size, input.union_by_size, input.path_compression);
  for (const operation of input.operations) {
    if (operation[0] === 'union') {
      t.note(`Union ${operation[1]} and ${operation[2]}`);
      sets.union(operation[1], operation[2]);
    } else if (operation[0] === 'find') {
      t.note(`Find ${operation[1]}`);
      sets.find(operation[1]);
    }
  }
}
