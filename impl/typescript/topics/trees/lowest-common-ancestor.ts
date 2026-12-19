// Lowest common ancestor by binary lifting: a table of every node's 1st, 2nd, 4th, 8th... ancestor lets two nodes climb to where their paths meet in O(log n) jumps.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/**
 * Answers lowest-common-ancestor queries on a rooted tree.
 *
 * up[k][v] is the ancestor 2^k levels above v. The root counts as its own parent, so a
 * jump past the top stops at the root. Each row follows from the row above:
 * up[k][v] = up[k - 1][up[k - 1][v]], two jumps of half the length.
 */
export class BinaryLifting {
  private readonly t: Tracer;
  private readonly tree: TracedGraph;
  private readonly n: number;
  private readonly levels: number;
  private readonly up: TracedGrid;
  private readonly depth: number[];
  private marked: number[] = []; // nodes the last query marked

  constructor(t: Tracer, tree: TracedGraph, root: number) {
    this.t = t;
    this.tree = tree;
    this.n = tree.size();
    let levels = 1;
    while (2 ** levels < this.n) {
      levels += 1; // jumps of 1, 2, ..., 2^(levels - 1) add up to at least n - 1, the deepest depth
    }
    this.levels = levels;
    const rows: string[] = [];
    for (let k = 0; k < this.levels; k++) {
      rows.push(`${2 ** k} up`);
    }
    const cols: string[] = [];
    for (let v = 0; v < this.n; v++) {
      cols.push(tree.label(v));
    }
    this.up = t.table('up', rows, cols);
    this.depth = new Array<number>(this.n).fill(0);
    this.parents(root);
    this.fill();
  }

  /** Breadth-first from the root: every node's depth (beside it) and parent (row 1 up). */
  private parents(root: number): void {
    this.t.note('Breadth-first from the root: the depth of each node, and its parent in row 1 up');
    const queue = this.t.queue('queue', 'tree');
    const seen = new Array<boolean>(this.n).fill(false);
    seen[root] = true;
    this.tree.setValue(root, 0);
    this.up.set(0, root, root); // the root is its own parent
    queue.push(root);
    while (!queue.empty()) {
      const u = queue.pop();
      for (const v of this.tree.neighbors(u)) {
        if (!seen[v]) {
          seen[v] = true;
          this.depth[v] = this.depth[u] + 1;
          this.tree.setValue(v, this.depth[v]);
          this.up.set(0, v, u);
          queue.push(v);
        }
      }
    }
  }

  /** Row k from row k - 1: going up 2^k is going up 2^(k-1) twice. */
  private fill(): void {
    for (let k = 1; k < this.levels; k++) {
      this.t.note(`Row ${2 ** k} up: ${2 ** (k - 1)} up, then ${2 ** (k - 1)} up again from there`);
      for (let v = 0; v < this.n; v++) {
        const halfway = this.up.get(k - 1, v);
        const above = this.up.get(k - 1, halfway);
        this.up.set(k, v, above);
      }
    }
  }

  /** The deepest node that is an ancestor of both a and b (a node counts as its own ancestor). */
  lca(a: number, b: number): number {
    for (const node of this.marked) {
      this.tree.markNode(node, 'idle');
    }
    this.marked = [];
    this.t.note(`Lowest common ancestor of ${this.tree.label(a)} and ${this.tree.label(b)}`);
    this.mark(a, 'active');
    this.mark(b, 'active');
    if (this.depth[a] < this.depth[b]) {
      const held = a;
      a = b;
      b = held; // let a be the deeper one
    }
    const diff = this.depth[a] - this.depth[b];
    if (diff > 0) {
      this.t.note(`${this.tree.label(a)} is ${diff} levels deeper: lift it by the powers of two that add up to ${diff}`);
    }
    for (let k = 0; k < this.levels; k++) {
      if (((diff >> k) & 1) !== 0) {
        const above = this.up.get(k, a);
        this.climb(a, above);
        a = above;
      }
    }
    if (a === b) {
      this.t.note('They meet: one node was an ancestor of the other');
    } else {
      this.t.note('Same depth, different nodes: lift both by each power of two, largest first, unless they would meet');
      for (let k = this.levels - 1; k >= 0; k--) {
        const aboveA = this.up.get(k, a);
        const aboveB = this.up.get(k, b);
        if (aboveA !== aboveB) { // still below the meeting point: take the jump
          this.climb(a, aboveA);
          this.climb(b, aboveB);
          a = aboveA;
          b = aboveB;
        }
      }
      const parent = this.up.get(0, a); // a and b are now children of the answer
      this.mark(a, 'visited');
      this.mark(b, 'visited');
      a = parent;
    }
    this.mark(a, 'path');
    this.t.set('lca', this.tree.label(a));
    return a;
  }

  /** Show a climber leaving one node for another. */
  private climb(old: number, next: number): void {
    this.mark(old, 'visited');
    this.mark(next, 'active');
  }

  private mark(node: number, state: string): void {
    this.tree.markNode(node, state);
    if (!this.marked.includes(node)) {
      this.marked.push(node);
    }
  }
}

export function run(input: { tree: GraphSpec; root: number; queries: [number, number][] }, t: Tracer): void {
  const tree = t.graph('tree', input.tree);
  const lifting = new BinaryLifting(t, tree, input.root);
  for (const [a, b] of input.queries) {
    lifting.lca(a, b);
  }
}
