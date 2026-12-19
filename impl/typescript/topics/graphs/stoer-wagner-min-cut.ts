// Stoer-Wagner minimum cut: order the nodes by how tightly each joins the ones before it, then merge the last two.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/**
 * An undirected weighted graph whose nodes can be merged.
 *
 * Each surviving node stands for a group of the original nodes. `weight[a][b]` is the total
 * weight of the edges between groups a and b, and one of those edges, `carrier[a][b]`, is shown
 * with that total; any others between the two groups are ruled out.
 */
class Contraction {
  readonly g: TracedGraph;
  readonly tail: number[];
  readonly head: number[];
  readonly original: number[];
  readonly weight: number[][];
  readonly carrier: number[][]; // an edge between the two groups, or -1
  readonly members: number[][];
  readonly alive: boolean[];
  readonly shown: boolean[]; // whether the node has a number beside it
  readonly absorbed: boolean[]; // whether the edge is ruled out

  constructor(g: TracedGraph) {
    this.g = g;
    const n = g.size();
    this.tail = g.edges().map((e) => e.u);
    this.head = g.edges().map((e) => e.v);
    this.original = g.edges().map((e) => Math.trunc(e.weight));
    this.weight = Array.from({ length: n }, () => new Array<number>(n).fill(0));
    this.carrier = Array.from({ length: n }, () => new Array<number>(n).fill(-1));
    for (let k = 0; k < this.original.length; k++) {
      const u = this.tail[k];
      const v = this.head[k];
      this.weight[u][v] += this.original[k];
      this.weight[v][u] += this.original[k];
      this.carrier[u][v] = k;
      this.carrier[v][u] = k;
    }
    this.members = Array.from({ length: n }, (_, u) => [u]);
    this.alive = new Array<boolean>(n).fill(true);
    this.shown = new Array<boolean>(n).fill(false);
    this.absorbed = new Array<boolean>(this.original.length).fill(false);
  }

  /** Groups a and b are joined by this total weight: show it on the edge that carries it. */
  connect(a: number, b: number, weight: number): void {
    this.weight[a][b] = weight;
    this.weight[b][a] = weight;
    const k = this.carrier[a][b];
    this.g.setWeight(this.tail[k], this.head[k], weight);
  }

  /** Fold group `gone` into group `keep`: every edge out of `gone` now leaves `keep`. */
  merge(keep: number, gone: number): void {
    let k = this.carrier[keep][gone];
    if (k !== -1) {
      this.absorbed[k] = true;
      this.g.markEdge(this.tail[k], this.head[k], 'rejected'); // inside one group now: no cut can use it
    }
    for (let x = 0; x < this.g.size(); x++) {
      if (this.alive[x] && x !== keep && x !== gone && this.weight[gone][x] > 0) {
        if (this.carrier[keep][x] === -1) {
          this.carrier[keep][x] = this.carrier[gone][x]; // the edge out of `gone` carries on as it is
          this.carrier[x][keep] = this.carrier[gone][x];
          this.weight[keep][x] = this.weight[gone][x];
          this.weight[x][keep] = this.weight[gone][x];
        } else {
          this.connect(keep, x, this.weight[keep][x] + this.weight[gone][x]);
          k = this.carrier[gone][x];
          this.absorbed[k] = true;
          this.g.markEdge(this.tail[k], this.head[k], 'rejected'); // its weight now counts on the other edge
        }
      }
    }
    this.alive[gone] = false;
    this.members[keep].push(...this.members[gone]);
    this.g.markNode(gone, 'rejected');
  }
}

function names(g: TracedGraph, group: number[]): string {
  const labels = [...group].sort((a, b) => a - b).map((u) => g.label(u));
  return labels.length === 1 ? labels[0] : labels.slice(0, -1).join(', ') + ' and ' + labels[labels.length - 1];
}

/**
 * Add the groups one at a time, always the one joined most heavily to those already added.
 *
 * Returns the last two added and the weight joining the last one to all the others: the cut of the phase.
 */
function phase(net: Contraction): [number, number, number] {
  const g = net.g;
  const n = g.size();
  const added = new Array<boolean>(n).fill(false);
  const joined = new Array<number>(n).fill(0); // the weight joining each group to the groups added so far
  let remaining = net.alive.filter((a) => a).length;
  let current = net.alive.indexOf(true);
  let before = -1;
  for (;;) {
    added[current] = true;
    remaining -= 1;
    g.markNode(current, 'visited');
    if (remaining === 0) {
      break;
    }
    for (let x = 0; x < n; x++) {
      if (net.alive[x] && !added[x] && net.weight[current][x] > 0) {
        const k = net.carrier[current][x];
        g.inspect(net.tail[k], net.head[k]);
        joined[x] += net.weight[current][x];
        g.setValue(x, joined[x]);
        net.shown[x] = true;
      }
    }
    let best = -1;
    for (let x = 0; x < n; x++) {
      if (net.alive[x] && !added[x] && (best === -1 || joined[x] > joined[best])) {
        best = x;
      }
    }
    before = current;
    current = best;
  }
  g.markNode(before, 'pivot');
  g.markNode(current, 'target');
  return [before, current, joined[current]];
}

/** Return the weight of a minimum cut and, for each node, whether it is on the first side of it. */
export function minCut(g: TracedGraph, t: Tracer): [number, boolean[]] {
  const net = new Contraction(g);
  const n = g.size();
  let best = -1;
  let side: number[] = [];
  for (let number = 1; number < n; number++) {
    t.set('phase', number);
    if (number > 1) {
      for (let u = 0; u < n; u++) { // wipe the last phase's marks and numbers
        if (net.alive[u]) {
          g.markNode(u, 'idle');
          if (net.shown[u]) {
            net.shown[u] = false;
            g.setValue(u, null);
          }
        }
      }
    }
    const [before, last, cut] = phase(net);
    t.set('cut of the phase', cut);
    t.note(`Cut of the phase: ${names(g, net.members[last])} against the rest, weight ${cut}`);
    if (best === -1 || cut < best) {
      best = cut;
      side = [...net.members[last]];
      t.set('best cut', best);
    }
    net.merge(before, last);
  }

  // Show the best cut on the original graph.
  const onSide = new Array<boolean>(n).fill(false);
  for (const u of side) {
    onSide[u] = true;
  }
  for (let u = 0; u < n; u++) {
    if (net.shown[u]) {
      g.setValue(u, null);
    }
    g.markNode(u, onSide[u] ? 'visited' : 'idle');
  }
  for (let k = 0; k < net.original.length; k++) {
    const u = net.tail[k];
    const v = net.head[k];
    if (g.weight(u, v) !== net.original[k]) {
      g.setWeight(u, v, net.original[k]);
    }
    if (onSide[u] !== onSide[v]) {
      g.markEdge(u, v, 'target');
    } else if (net.absorbed[k]) {
      g.markEdge(u, v, 'idle');
    }
  }
  if (n > 1) {
    t.note(`The lightest cut of any phase is a minimum cut: ${names(g, side)} against the rest, weight ${best}`);
  }
  return [best, onSide];
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  minCut(t.graph('g', input.graph), t);
}
