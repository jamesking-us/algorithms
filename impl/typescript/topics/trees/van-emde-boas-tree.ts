// A van Emde Boas tree: a set of integers below u split into sqrt(u) clusters of sqrt(u), plus a summary of which clusters are in use, so insert and successor take O(log log u).
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * One van Emde Boas structure over the universe 0..u-1, u = 2, 4, 16, 256, ...
 *
 * Its box shows its minimum and maximum (one number if they are equal, none if it is empty).
 * The minimum is kept only here; every other value x is also in cluster high(x), as low(x).
 * The summary is a structure over 0..sqrt(u)-1 holding the numbers of the clusters in use.
 * Clusters and the summary are made the first time something goes into them.
 */
class Veb {
  readonly u: number;
  readonly rootU: number;
  readonly box: TracedNode;
  summary: Veb | null = null;
  readonly clusters: (Veb | null)[];

  constructor(nodes: TracedNodes, u: number) {
    this.u = u;
    let rootU = 2; // sqrt(u): u is 2 to the power of a power of two
    while (rootU * rootU < u) {
      rootU *= rootU;
    }
    this.rootU = rootU;
    this.box = nodes.createKeys([]);
    this.box.note(`u=${u}`);
    this.clusters = u > 2 ? new Array<Veb | null>(this.rootU).fill(null) : [];
  }

  empty(): boolean {
    return this.box.keyCount() === 0;
  }

  minimum(): number {
    return this.box.key(0);
  }

  maximum(): number {
    return this.box.key(this.box.keyCount() - 1);
  }

  setMinMax(lo: number, hi: number): void {
    this.box.setKeys(lo === hi ? [lo] : [lo, hi]);
  }

  /** Which cluster x belongs to. */
  high(x: number): number {
    return Math.floor(x / this.rootU);
  }

  /** Where x is within its cluster. */
  low(x: number): number {
    return x % this.rootU;
  }

  index(high: number, low: number): number {
    return high * this.rootU + low;
  }
}

export class VanEmdeBoasTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly root: Veb;
  private marked: TracedNode[] = []; // boxes the last operation visited

  constructor(t: Tracer, universe: number) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
    this.root = new Veb(this.nodes, universe);
    this.nodes.pointer('root', this.root.box);
  }

  insert(x: number): void {
    this.clearMarks();
    this.t.note(`Insert ${x}`);
    this.insertIn(this.root, x);
  }

  private insertIn(v: Veb, x: number): void {
    this.visit(v);
    if (v.empty()) {
      v.setMinMax(x, x); // an empty structure takes x as its minimum and maximum, and nothing below changes
      return;
    }
    const lo = v.minimum();
    const hi = v.maximum();
    if (x === lo || x === hi) {
      return; // already in the set
    }
    if (x < lo) {
      this.t.note(`${x} is the new minimum here; the old minimum, ${lo}, goes down instead`);
      v.setMinMax(x, hi);
      x = lo;
    }
    if (v.u > 2) {
      const h = v.high(x);
      const cluster = this.cluster(v, h);
      if (cluster.empty()) {
        // The only recursive call that does real work: the cluster's own insert is O(1).
        this.t.note(`${x} goes to cluster ${h} as ${v.low(x)}. The cluster is empty: record ${h} in the summary`);
        this.insertIn(this.summaryOf(v), h);
        this.visit(cluster);
        cluster.setMinMax(v.low(x), v.low(x));
      } else {
        this.t.note(`${x} goes to cluster ${h} as ${v.low(x)}`);
        this.insertIn(cluster, v.low(x));
      }
    }
    if (x > hi) {
      v.setMinMax(v.minimum(), x);
    }
  }

  /** Cluster h of v, made now if it has never been used. */
  private cluster(v: Veb, h: number): Veb {
    let cluster = v.clusters[h];
    if (cluster === null) {
      cluster = new Veb(this.nodes, v.rootU);
      v.clusters[h] = cluster;
      v.box.setChild(`c${h}`, cluster.box);
    }
    return cluster;
  }

  private summaryOf(v: Veb): Veb {
    if (v.summary === null) {
      v.summary = new Veb(this.nodes, v.rootU);
      v.box.setChild('summary', v.summary.box);
    }
    return v.summary;
  }

  /** The smallest value in the set that is larger than x, or null. */
  successor(x: number): number | null {
    this.clearMarks();
    this.t.note(`Successor of ${x}`);
    const found = this.successorIn(this.root, x);
    this.t.set('successor', found === null ? 'none' : found);
    return found;
  }

  private successorIn(v: Veb, x: number): number | null {
    this.visit(v);
    if (v.empty()) {
      return null;
    }
    if (v.u === 2) {
      return x === 0 && v.maximum() === 1 ? 1 : null;
    }
    const lo = v.minimum();
    if (x < lo) {
      this.t.note(`${x} is below the minimum here: the answer is the minimum, ${lo}`);
      return lo;
    }
    const h = v.high(x);
    const l = v.low(x);
    const cluster = v.clusters[h];
    if (cluster !== null && !cluster.empty()) {
      this.visit(cluster);
      if (l < cluster.maximum()) {
        // The answer is in x's own cluster: one recursive call, and the summary is not needed.
        this.t.note(`${x} is ${l} in cluster ${h}, below the cluster's maximum: look inside the cluster`);
        const offset = this.successorIn(cluster, l)!;
        return v.index(h, offset);
      }
    }
    // Otherwise it is the minimum of the next cluster in use, which the summary knows.
    this.t.note(`Nothing after ${x} in cluster ${h}: ask the summary for the next cluster in use`);
    if (v.summary === null) {
      return null;
    }
    const nextCluster = this.successorIn(v.summary, h);
    if (nextCluster === null) {
      return null;
    }
    const next = v.clusters[nextCluster]!;
    this.visit(next);
    this.t.note(`The answer is the minimum of cluster ${nextCluster}`);
    const offset = next.minimum();
    return v.index(nextCluster, offset);
  }

  private visit(v: Veb): void {
    if (!this.marked.includes(v.box)) {
      v.box.mark('active');
      this.marked.push(v.box);
    }
  }

  private clearMarks(): void {
    for (const box of this.marked) {
      box.mark('idle');
    }
    this.marked = [];
  }

  /** The values in the set in increasing order, untraced. */
  toArray(): number[] {
    const out: number[] = [];
    this.collect(this.root, 0, out);
    return out.sort((a, b) => a - b);
  }

  /** Every value but the minimum is in a cluster, except in a structure over 0..1, which holds both itself. */
  private collect(v: Veb | null, base: number, out: number[]): void {
    if (v === null || v.empty()) {
      return;
    }
    out.push(base + v.box.peekKey(0));
    if (v.u === 2) {
      if (v.box.keyCount() === 2) {
        out.push(base + v.box.peekKey(1));
      }
      return;
    }
    v.clusters.forEach((cluster, h) => {
      this.collect(cluster, base + v.index(h, 0), out);
    });
  }
}

type Operation = [string, ...number[]];

function apply(tree: VanEmdeBoasTree, operation: Operation): void {
  const name = operation[0];
  if (name === 'insert') {
    tree.insert(operation[1]);
  } else if (name === 'successor') {
    tree.successor(operation[1]);
  }
}

export function run(input: { universe: number; operations: Operation[] }, t: Tracer): void {
  const tree = new VanEmdeBoasTree(t, input.universe);
  for (const operation of input.operations) {
    apply(tree, operation);
  }
}
