// Edmonds-Karp maximum flow: keep pushing flow along the shortest path that still has room.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const FLOW = 0; // the two rows of the table
const CAPACITY = 1;

/** A directed graph whose edge weights are capacities, and the flow currently on each edge. */
class FlowNetwork {
  private readonly g: TracedGraph;
  readonly tail: number[];
  readonly head: number[];
  readonly capacity: number[];
  readonly flow: number[];
  private readonly table: TracedGrid;
  private readonly touching: number[][]; // the edges into and out of each node

  constructor(g: TracedGraph, t: Tracer) {
    this.g = g;
    const edges = g.edges();
    this.tail = edges.map((e) => e.u);
    this.head = edges.map((e) => e.v);
    this.capacity = edges.map((e) => Math.trunc(e.weight));
    this.flow = new Array<number>(this.capacity.length).fill(0);
    const names = edges.map((e) => `${g.label(e.u)}→${g.label(e.v)}`);
    this.table = t.table('edges', ['flow', 'limit'], names);
    this.touching = Array.from({ length: g.size() }, () => []);
    for (let k = 0; k < this.capacity.length; k++) {
      this.table.set(CAPACITY, k, this.capacity[k]);
      this.table.set(FLOW, k, 0);
      g.labelEdge(this.tail[k], this.head[k], `0/${this.capacity[k]}`);
      this.touching[this.tail[k]].push(k);
      this.touching[this.head[k]].push(k);
    }
  }

  otherEnd(k: number, u: number): number {
    return this.tail[k] === u ? this.head[k] : this.tail[k];
  }

  /** How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards. */
  room(k: number, u: number): number {
    return this.tail[k] === u ? this.capacity[k] - this.flow[k] : this.flow[k];
  }

  /**
   * Breadth-first search using only edges with room.
   *
   * Returns, for every node reached, the edge it was reached by (-1 for the source and for
   * nodes not reached). The search stops as soon as it reaches the sink.
   */
  search(source: number, sink: number): number[] {
    const via = new Array<number>(this.g.size()).fill(-1);
    const queue = [source];
    for (let i = 0; i < queue.length; i++) { // the list grows while it is being read: it is the queue
      const u = queue[i];
      for (const k of this.touching[u]) {
        const v = this.otherEnd(k, u);
        if (this.room(k, u) > 0 && v !== source && via[v] === -1) {
          this.g.inspect(this.tail[k], this.head[k]);
          via[v] = k;
          queue.push(v);
          if (v === sink) {
            return via;
          }
        }
      }
    }
    return via;
  }

  /** Send `amount` more out of u along edge k. Against the edge's direction, that removes flow. */
  push(k: number, u: number, amount: number): void {
    this.flow[k] += this.tail[k] === u ? amount : -amount;
    this.table.set(FLOW, k, this.flow[k]);
    this.g.labelEdge(this.tail[k], this.head[k], `${this.flow[k]}/${this.capacity[k]}`);
    if (this.flow[k] === this.capacity[k]) {
      this.g.markEdge(this.tail[k], this.head[k], 'rejected'); // full: no room left forwards
    } else if (this.flow[k] > 0) {
      this.g.markEdge(this.tail[k], this.head[k], 'visited');
    } else {
      this.g.markEdge(this.tail[k], this.head[k], 'idle');
    }
  }
}

/** Return the value of a maximum flow, the flow on each edge, and which nodes are on the source's side of a minimum cut. */
export function maxFlow(g: TracedGraph, t: Tracer, source: number, sink: number): [number, number[], boolean[]] {
  const net = new FlowNetwork(g, t);
  g.markNode(sink, 'target');
  let total = 0;
  t.set('total flow', 0);

  let via = net.search(source, sink);
  while (via[sink] !== -1) {
    // Walk back from the sink to recover the path: each step is [edge, the node the flow leaves].
    const steps: [number, number][] = [];
    let v = sink;
    while (v !== source) {
      const u = net.otherEnd(via[v], v);
      steps.push([via[v], u]);
      v = u;
    }
    steps.reverse();

    const bottleneck = Math.min(...steps.map(([k, u]) => net.room(k, u)));
    for (const [k] of steps) {
      g.markEdge(net.tail[k], net.head[k], 'path');
    }
    t.set('bottleneck', bottleneck);
    for (const [k, u] of steps) {
      if (net.tail[k] !== u) {
        t.note(
          `The path runs backwards along ${g.label(net.tail[k])} → ${g.label(net.head[k])}: ` +
            `${bottleneck} of that edge's flow is sent another way`,
        );
      }
      net.push(k, u, bottleneck);
    }
    total += bottleneck;
    t.set('total flow', total);
    via = net.search(source, sink);
  }

  t.note('The search no longer reaches the sink. What it did reach is the source\'s side of a minimum cut');
  const sourceSide = Array.from({ length: g.size() }, (_, u) => u === source || via[u] !== -1);
  for (let u = 0; u < g.size(); u++) {
    if (sourceSide[u]) {
      g.markNode(u, 'visited');
    }
  }
  let cut = 0;
  for (let k = 0; k < net.capacity.length; k++) {
    if (sourceSide[net.tail[k]] && !sourceSide[net.head[k]]) {
      g.markEdge(net.tail[k], net.head[k], 'target');
      cut += net.capacity[k];
    }
  }
  t.set('cut capacity', cut);
  return [total, net.flow, sourceSide];
}

export function run(input: { graph: GraphSpec; source: number; sink: number }, t: Tracer): void {
  maxFlow(t.graph('g', input.graph), t, input.source, input.sink);
}
