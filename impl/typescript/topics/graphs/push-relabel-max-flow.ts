// Push-relabel maximum flow: flood the network from a raised source, then let each node pass its surplus downhill.
import type { GraphSpec, TracedGraph, TracedGrid, TracedQueue, Tracer } from '#algoviz';

const HEIGHT = 0; // the two rows of the table
const EXCESS = 1;

/**
 * A directed graph whose edge weights are capacities, with a height and an excess at each node.
 *
 * The flow on an edge may leave a node holding more than it passes on: that surplus is its excess.
 */
class Preflow {
  readonly g: TracedGraph;
  readonly t: Tracer;
  readonly tail: number[];
  readonly head: number[];
  readonly capacity: number[];
  readonly flow: number[];
  readonly touching: number[][]; // the edges into and out of each node
  readonly height: number[];
  readonly excess: number[];
  readonly current: number[]; // where each node resumes in its list of edges
  readonly table: TracedGrid;
  readonly active: TracedQueue<number>;
  readonly queued: boolean[];
  explained = false; // whether the note about returning flow to the source has been shown

  constructor(g: TracedGraph, t: Tracer) {
    this.g = g;
    this.t = t;
    this.tail = g.edges().map((e) => e.u);
    this.head = g.edges().map((e) => e.v);
    this.capacity = g.edges().map((e) => Math.trunc(e.weight));
    this.flow = new Array<number>(this.capacity.length).fill(0);
    const n = g.size();
    this.touching = Array.from({ length: n }, () => []);
    this.height = new Array<number>(n).fill(0);
    this.excess = new Array<number>(n).fill(0);
    this.current = new Array<number>(n).fill(0);
    const labels: string[] = [];
    for (let u = 0; u < n; u++) {
      labels.push(g.label(u));
    }
    this.table = t.table('nodes', ['height', 'excess'], labels);
    this.active = t.queue('active', 'g');
    this.queued = new Array<boolean>(n).fill(false);
    for (let k = 0; k < this.capacity.length; k++) {
      g.labelEdge(this.tail[k], this.head[k], `0/${this.capacity[k]}`);
      this.touching[this.tail[k]].push(k);
      this.touching[this.head[k]].push(k);
    }
    for (let u = 0; u < n; u++) {
      this.table.set(HEIGHT, u, 0);
      this.table.set(EXCESS, u, 0);
    }
  }

  otherEnd(k: number, u: number): number {
    return this.tail[k] === u ? this.head[k] : this.tail[k];
  }

  /** How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards. */
  room(k: number, u: number): number {
    return this.tail[k] === u ? this.capacity[k] - this.flow[k] : this.flow[k];
  }

  /** Move `amount` of u's excess along edge k. Against the edge's direction, that removes flow. */
  push(k: number, u: number, amount: number): void {
    const v = this.otherEnd(k, u);
    this.flow[k] += this.tail[k] === u ? amount : -amount;
    this.g.labelEdge(this.tail[k], this.head[k], `${this.flow[k]}/${this.capacity[k]}`);
    if (this.flow[k] === this.capacity[k]) {
      this.g.markEdge(this.tail[k], this.head[k], 'rejected'); // full: no room left forwards
    } else if (this.flow[k] > 0) {
      this.g.markEdge(this.tail[k], this.head[k], 'visited');
    } else {
      this.g.markEdge(this.tail[k], this.head[k], 'idle');
    }
    this.excess[u] -= amount;
    this.table.set(EXCESS, u, this.excess[u]);
    this.excess[v] += amount;
    this.table.set(EXCESS, v, this.excess[v]);
  }

  setHeight(u: number, h: number): void {
    this.height[u] = h;
    this.table.set(HEIGHT, u, h);
    this.g.setValue(u, h);
  }

  /** Raise u to one above its lowest neighbour that it can still send to. */
  relabel(u: number): void {
    let lowest = -1;
    for (const k of this.touching[u]) {
      const v = this.otherEnd(k, u);
      if (this.room(k, u) > 0 && (lowest === -1 || this.height[v] < lowest)) {
        lowest = this.height[v];
      }
    }
    this.setHeight(u, lowest + 1);
  }

  activate(v: number): void {
    if (!this.queued[v]) {
      this.queued[v] = true;
      this.active.push(v);
      this.g.markNode(v, 'frontier');
    }
  }

  /** Push u's excess downhill, one step at a time, raising u whenever nothing below it has room. */
  discharge(u: number, source: number, sink: number): void {
    this.g.markNode(u, 'active');
    while (this.excess[u] > 0) {
      if (this.current[u] === this.touching[u].length) {
        this.relabel(u);
        this.current[u] = 0;
        continue;
      }
      const k = this.touching[u][this.current[u]];
      const v = this.otherEnd(k, u);
      if (this.room(k, u) > 0) {
        this.g.inspect(this.tail[k], this.head[k]);
        if (this.height[u] === this.height[v] + 1) {
          if (v === source && !this.explained) {
            this.explained = true;
            this.t.note(`${this.g.label(u)} is higher than the source: its surplus goes back where it came from`);
          }
          this.push(k, u, Math.min(this.excess[u], this.room(k, u)));
          if (v !== source && v !== sink) {
            this.activate(v);
          }
          continue;
        }
      }
      this.current[u] += 1;
    }
    this.g.markNode(u, 'idle');
  }
}

/** Return the value of a maximum flow, the flow on each edge, and which nodes are on the source's side of a minimum cut. */
export function maxFlow(g: TracedGraph, t: Tracer, source: number, sink: number): [number, number[], boolean[]] {
  const net = new Preflow(g, t);
  const n = g.size();
  g.markNode(sink, 'target');
  for (let u = 0; u < n; u++) {
    g.setValue(u, 0);
  }
  net.setHeight(source, n);
  for (const k of net.touching[source]) {
    if (net.tail[k] === source) {
      net.push(k, source, net.capacity[k]); // fill every edge out of the source
      if (net.head[k] !== sink) {
        net.activate(net.head[k]);
      }
    }
  }

  while (!net.active.empty()) {
    const u = net.active.pop();
    net.queued[u] = false;
    net.discharge(u, source, sink);
  }

  const total = net.excess[sink];
  t.set('total flow', total);
  // Some height between 0 and n is empty, and flow never goes down more than one step:
  // nothing can cross that gap, so the nodes above it are the source's side of a minimum cut.
  let gap = 1;
  while (net.height.includes(gap)) {
    gap += 1;
  }
  t.note(`No node has excess and none is at height ${gap}. The nodes above that gap are the source's side of a minimum cut`);
  const sourceSide = net.height.map((h) => h > gap);
  for (let u = 0; u < n; u++) {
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
