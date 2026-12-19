// Chu-Liu/Edmonds: the cheapest set of edges that reaches every node from a root, by choosing and contracting cycles.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** An edge of a contracted graph: (tail, head, weight, original edge). */
type Edge = [number, number, number, number];

/**
 * A directed weighted graph, the root, and what the contractions have done to it so far.
 *
 * An edge of a contracted graph is still one of the original edges, with its ends renamed:
 * a node made by contracting a cycle gets a new number from n upwards.
 */
class Arborescence {
  readonly g: TracedGraph;
  readonly t: Tracer;
  readonly root: number;
  readonly tail: number[];
  readonly head: number[];
  readonly original: number[];
  readonly state: string[]; // how each edge is marked
  readonly members: number[][]; // the original nodes inside each node, contracted ones included
  readonly taken: number[]; // how much has been taken off every edge into each original node
  contractions = 0;

  constructor(g: TracedGraph, t: Tracer, root: number) {
    this.g = g;
    this.t = t;
    this.root = root;
    const n = g.size();
    this.tail = g.edges().map((e) => e.u);
    this.head = g.edges().map((e) => e.v);
    this.original = g.edges().map((e) => Math.trunc(e.weight));
    this.state = new Array<string>(this.original.length).fill('idle');
    this.members = Array.from({ length: n }, (_, u) => [u]);
    this.taken = new Array<number>(n).fill(0);
  }

  paint(k: number, state: string): void {
    if (this.state[k] !== state) {
      this.state[k] = state;
      this.g.markEdge(this.tail[k], this.head[k], state);
    }
  }

  names(group: number[]): string {
    const labels = [...group].sort((a, b) => a - b).map((u) => this.g.label(u));
    return labels.length === 1 ? labels[0] : labels.slice(0, -1).join(', ') + ' and ' + labels[labels.length - 1];
  }

  /**
   * The original edges of a cheapest arborescence of this graph, or null if some node cannot be reached.
   *
   * `edges` are (tail, head, weight, original edge) with the ends as numbered in this graph.
   */
  solve(nodes: number[], edges: Edge[], depth: number): number[] | null {
    this.t.enter('solve', { depth, nodes: nodes.length });
    // Every node but the root takes its cheapest incoming edge (the first, if several tie).
    const cheapest = new Map<number, number>(nodes.map((v) => [v, -1])); // an index into `edges`
    const cheapestOf = (v: number): number => cheapest.get(v)!;
    edges.forEach(([, v, w, k], i) => {
      if (v !== this.root) {
        this.g.inspect(this.tail[k], this.head[k]);
        if (cheapestOf(v) === -1 || w < edges[cheapestOf(v)][2]) {
          cheapest.set(v, i);
        }
      }
    });
    for (const v of nodes) {
      if (v === this.root) {
        continue;
      }
      if (cheapestOf(v) === -1) {
        this.t.note(`No edge leads into ${this.names(this.members[v])} from anywhere else, so the root cannot reach it`);
        for (const x of this.members[v]) {
          this.g.markNode(x, 'rejected');
        }
        this.t.exit();
        return null;
      }
      this.paint(edges[cheapestOf(v)][3], 'frontier');
    }

    const parent = new Map<number, number>();
    for (const v of nodes) {
      if (v !== this.root) {
        parent.set(v, edges[cheapestOf(v)][0]);
      }
    }
    const cycle = this.findCycle(nodes, parent);
    if (cycle.length === 0) {
      this.t.exit();
      return nodes.filter((v) => v !== this.root).map((v) => edges[cheapestOf(v)][3]);
    }

    // Contract the cycle into one new node. An edge entering the cycle at v now costs what it
    // would add to the cycle: its weight less the weight of v's own choice, which it replaces.
    const inside = new Set(cycle);
    const group = cycle.flatMap((v) => this.members[v]);
    this.t.note(`The cheapest edges into ${this.names(group)} form a cycle: contract it into one node`);
    for (const v of cycle) {
      this.paint(edges[cheapestOf(v)][3], 'active');
    }
    const merged = this.members.length;
    this.members.push(group);
    this.contractions += 1;
    const contracted: Edge[] = [];
    for (const [u, v, w, k] of edges) {
      if (inside.has(u) && inside.has(v)) {
        if (this.state[k] !== 'active') {
          this.paint(k, 'rejected'); // inside the cycle: it can never be needed
        }
      } else if (inside.has(v)) {
        const reduced = w - edges[cheapestOf(v)][2];
        if (reduced !== w) {
          this.g.setWeight(this.tail[k], this.head[k], reduced);
        }
        contracted.push([u, merged, reduced, k]);
      } else if (inside.has(u)) {
        contracted.push([merged, v, w, k]);
      } else {
        contracted.push([u, v, w, k]);
      }
    }
    for (const v of cycle) {
      for (const x of this.members[v]) {
        this.taken[x] += edges[cheapestOf(v)][2];
        this.g.setValue(x, this.taken[x]);
      }
    }
    const rest = [...nodes.filter((v) => !inside.has(v)), merged];

    const chosen = this.solve(rest, contracted, depth + 1);
    if (chosen === null) {
      this.t.exit();
      return null;
    }
    // Expand: exactly one chosen edge enters the cycle. At the node where it enters, it
    // replaces that node's own choice; every other edge of the cycle stays.
    const headHere = new Map<number, number>(edges.map(([, v, , k]) => [k, v]));
    const entry = chosen.find((k) => inside.has(headHere.get(k)!))!;
    const dropped = edges[cheapestOf(headHere.get(entry)!)][3];
    this.t.note(
      `Expand ${this.names(group)}: ${this.g.label(this.tail[entry])} → ${this.g.label(this.head[entry])} enters it, ` +
        `so ${this.g.label(this.tail[dropped])} → ${this.g.label(this.head[dropped])} leaves the cycle`,
    );
    this.paint(dropped, 'rejected');
    this.t.exit();
    return [...chosen, ...cycle.map((v) => edges[cheapestOf(v)][3]).filter((k) => k !== dropped)];
  }

  /** Follow each node's chosen edge backwards. Return the nodes of the first cycle met, in edge order, or []. */
  findCycle(nodes: number[], parent: Map<number, number>): number[] {
    const walk = new Map<number, number>(nodes.map((v) => [v, -1])); // which walk first reached each node
    for (const [number, start] of nodes.entries()) {
      let v = start;
      while (v !== this.root && walk.get(v) === -1) {
        walk.set(v, number);
        v = parent.get(v)!;
      }
      if (v !== this.root && walk.get(v) === number) {
        const cycle = [v];
        let u = parent.get(v)!;
        while (u !== v) {
          cycle.push(u);
          u = parent.get(u)!;
        }
        cycle.reverse();
        return cycle;
      }
    }
    return [];
  }
}

/** Return the edges (indices in input order) of a cheapest arborescence rooted at `root`, or null
 * if some node cannot be reached, and how many cycles were contracted. */
export function minArborescence(g: TracedGraph, t: Tracer, root: number): [number[] | null, number] {
  const a = new Arborescence(g, t, root);
  g.markNode(root, 'pivot');
  const edges: Edge[] = a.original.map((w, k) => [a.tail[k], a.head[k], w, k]);
  const nodes: number[] = [];
  for (let u = 0; u < g.size(); u++) {
    nodes.push(u);
  }
  const chosen = a.solve(nodes, edges, 0);
  if (chosen === null) {
    return [null, a.contractions];
  }

  // Show the answer on the original weights.
  for (let u = 0; u < g.size(); u++) {
    if (a.taken[u] > 0) {
      g.setValue(u, null);
    }
  }
  for (let k = 0; k < a.original.length; k++) {
    if (g.weight(a.tail[k], a.head[k]) !== a.original[k]) {
      g.setWeight(a.tail[k], a.head[k], a.original[k]);
    }
  }
  const inAnswer = new Array<boolean>(a.original.length).fill(false);
  let total = 0;
  for (const k of chosen) {
    inAnswer[k] = true;
    total += a.original[k];
  }
  for (let k = 0; k < a.original.length; k++) {
    if (inAnswer[k]) {
      a.paint(k, 'tree');
    } else if (a.state[k] !== 'rejected') {
      a.paint(k, 'idle');
    }
  }
  t.set('total weight', total);
  return [[...chosen].sort((x, y) => x - y), a.contractions];
}

export function run(input: { graph: GraphSpec; root: number }, t: Tracer): void {
  minArborescence(t.graph('g', input.graph), t, input.root);
}
