// Heavy-light decomposition: cut a tree into chains so that any path crosses only O(log n) of them, and lay each chain out as one stretch of an array.
import type { GraphSpec, TracedArray, TracedGraph, Tracer } from '#algoviz';

const NONE = -1;

/**
 * Path sums on a rooted tree whose nodes carry values.
 *
 * Every node's heavy child is the child with the largest subtree; the edge to it is heavy and
 * the edges to its other children are light. Heavy edges join into chains. The chains are laid
 * out one after another in `base`, each from its top node down, so every chain, and every
 * stretch of one, is a contiguous range. Going down a light edge at least halves the subtree,
 * so a path from any node to the root crosses at most log2(n) light edges.
 */
export class HeavyLight {
  private readonly t: Tracer;
  private readonly tree: TracedGraph;
  private readonly values: TracedArray;
  private readonly n: number;
  private readonly parent: number[];
  private readonly depth: number[];
  private readonly size: number[];
  private readonly heavy: number[];
  private readonly children: number[][];
  private readonly head: number[]; // the top node of each node's chain
  private readonly pos: number[]; // each node's position in base
  private readonly nodeAt: number[]; // the node at each position of base
  private readonly base: TracedArray;
  private readonly prefix: TracedArray;
  private nextPos = 0;
  private marked: number[] = []; // nodes the last query marked

  constructor(t: Tracer, tree: TracedGraph, root: number, values: TracedArray) {
    this.t = t;
    this.tree = tree;
    this.values = values;
    this.n = tree.size();
    this.parent = new Array<number>(this.n).fill(NONE);
    this.depth = new Array<number>(this.n).fill(0);
    this.size = new Array<number>(this.n).fill(0);
    this.heavy = new Array<number>(this.n).fill(NONE);
    this.children = Array.from({ length: this.n }, () => []);
    this.head = new Array<number>(this.n).fill(0);
    this.pos = new Array<number>(this.n).fill(0);
    this.nodeAt = new Array<number>(this.n).fill(0);
    this.base = t.array('base', new Array<number>(this.n).fill(0));
    this.prefix = t.array('prefix', new Array<number>(this.n + 1).fill(0));
    t.legend('tree', 'Heavy edge');
    t.legend('pivot', 'Chain head');
    this.t.note('Depth-first: the size of every subtree (beside each node), and each node\'s heavy child');
    this.sizes(root);
    this.t.note('Lay out the chains: follow heavy edges first, so a chain fills consecutive positions (now beside each node)');
    this.tree.markNode(root, 'pivot');
    this.decompose(root, root);
    this.prefixSums();
  }

  /** The size of u's subtree, and its heavy child: the child with the largest subtree (the first, on a tie). */
  private sizes(u: number): void {
    this.size[u] = 1;
    for (const v of this.tree.neighbors(u)) {
      if (v === this.parent[u]) {
        continue;
      }
      this.parent[v] = u;
      this.depth[v] = this.depth[u] + 1;
      this.children[u].push(v);
      this.sizes(v);
      this.size[u] += this.size[v];
      if (this.heavy[u] === NONE || this.size[v] > this.size[this.heavy[u]]) {
        this.heavy[u] = v;
      }
    }
    this.tree.setValue(u, this.size[u]);
  }

  /** Give u the next position, continue its chain down the heavy edge, then start a new chain at each light child. */
  private decompose(u: number, head: number): void {
    this.head[u] = head;
    this.pos[u] = this.nextPos;
    this.nodeAt[this.nextPos] = u;
    this.nextPos += 1;
    this.tree.setValue(u, this.pos[u]);
    const value = this.values.get(u);
    this.base.set(this.pos[u], value);
    if (this.heavy[u] !== NONE) {
      this.tree.markEdge(u, this.heavy[u], 'tree');
      this.decompose(this.heavy[u], head);
    }
    for (const v of this.children[u]) {
      if (v !== this.heavy[u]) {
        this.tree.markNode(v, 'pivot'); // a light child starts a chain of its own
        this.decompose(v, v);
      }
    }
  }

  /** prefix[i] is the sum of base[0..i-1], so any stretch of base sums with two reads. */
  private prefixSums(): void {
    this.t.note('Prefix sums over base: the sum of base[l..r] is prefix[r + 1] - prefix[l]');
    let running = 0;
    for (let i = 0; i < this.n; i++) {
      running += this.base.get(i);
      this.prefix.set(i + 1, running);
    }
  }

  /** The sum of the values on the path from u to v: one chain segment at a time. */
  pathSum(u: number, v: number): number {
    for (const node of this.marked) {
      this.tree.markNode(node, this.head[node] === node ? 'pivot' : 'idle');
    }
    this.marked = [];
    this.t.note(`Path from ${this.tree.label(u)} to ${this.tree.label(v)}`);
    this.mark(u, 'target');
    this.mark(v, 'target');
    let total = 0;
    let segments = 0;
    while (this.head[u] !== this.head[v]) {
      // The node whose chain head is deeper climbs: its whole stretch up to that head is on the path.
      if (this.depth[this.head[u]] < this.depth[this.head[v]]) {
        const held = u;
        u = v;
        v = held;
      }
      const top = this.head[u];
      total += this.segment(this.pos[top], this.pos[u]);
      segments += 1;
      this.t.set('segments', segments);
      u = this.parent[top]; // cross the light edge above the chain
    }
    if (this.depth[u] > this.depth[v]) {
      const held = u;
      u = v;
      v = held;
    }
    this.t.note('Both ends are on one chain now: one last stretch');
    total += this.segment(this.pos[u], this.pos[v]);
    segments += 1;
    this.t.set('segments', segments);
    this.t.set('sum', total);
    this.base.range('segment', 0, -1);
    return total;
  }

  /** The sum of base[lo..hi], a stretch of one chain, from two prefix sums. */
  private segment(lo: number, hi: number): number {
    this.base.range('segment', lo, hi);
    for (let i = lo; i <= hi; i++) {
      this.mark(this.nodeAt[i], 'path');
    }
    const upper = this.prefix.get(hi + 1);
    const lower = this.prefix.get(lo);
    return upper - lower;
  }

  private mark(node: number, state: string): void {
    this.tree.markNode(node, state);
    if (!this.marked.includes(node)) {
      this.marked.push(node);
    }
  }
}

interface Input {
  tree: GraphSpec;
  values: number[];
  root: number;
  queries: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  const tree = t.graph('tree', input.tree);
  const values = t.array('values', input.values);
  const decomposition = new HeavyLight(t, tree, input.root, values);
  for (const [u, v] of input.queries) {
    decomposition.pathSum(u, v);
  }
}
