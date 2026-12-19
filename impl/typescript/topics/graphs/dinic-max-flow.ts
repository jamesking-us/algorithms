// Dinic's maximum flow: layer the network by distance from the source, then fill every shortest path at once.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const FLOW = 0; // the two rows of the table
const CAPACITY = 1;

/** A directed graph whose edge weights are capacities, and the flow currently on each edge. */
class FlowNetwork {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  readonly tail: number[];
  readonly head: number[];
  readonly capacity: number[];
  readonly flow: number[];
  private readonly table: TracedGrid;
  private readonly touching: number[][]; // the edges into and out of each node
  level: number[]; // how many edges from the source, or -1 if out of reach
  private nextEdge: number[]; // where each node resumes in its list of edges
  private readonly deadEnd: boolean[];
  private explained = false; // whether the note about dead ends has been shown

  constructor(g: TracedGraph, t: Tracer) {
    this.g = g;
    this.t = t;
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
      this.touching[this.tail[k]].push(k);
      this.touching[this.head[k]].push(k);
    }
    this.level = new Array<number>(g.size()).fill(-1);
    this.nextEdge = new Array<number>(g.size()).fill(0);
    this.deadEnd = new Array<boolean>(g.size()).fill(false);
  }

  private otherEnd(k: number, u: number): number {
    return this.tail[k] === u ? this.head[k] : this.tail[k];
  }

  /** How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards. */
  private room(k: number, u: number): number {
    return this.tail[k] === u ? this.capacity[k] - this.flow[k] : this.flow[k];
  }

  /** Colour edge k by how full it is. */
  private show(k: number): void {
    if (this.flow[k] === this.capacity[k]) {
      this.g.markEdge(this.tail[k], this.head[k], 'rejected'); // full: no room left forwards
    } else if (this.flow[k] > 0) {
      this.g.markEdge(this.tail[k], this.head[k], 'visited');
    } else {
      this.g.markEdge(this.tail[k], this.head[k], 'idle');
    }
  }

  /**
   * Breadth-first search using only edges with room: give every node it reaches its level.
   *
   * Returns whether the sink was reached, and stops there: nothing as far away as the sink
   * can be on a shortest path to it. Each node's pointer goes back to its first edge.
   */
  findLevels(source: number, sink: number): boolean {
    const n = this.g.size();
    for (let u = 0; u < n; u++) {
      if (this.deadEnd[u]) {
        this.deadEnd[u] = false;
        this.g.markNode(u, 'idle');
      }
    }
    const shown = this.level.map((level) => level !== -1);
    this.level = new Array<number>(n).fill(-1);
    this.nextEdge = new Array<number>(n).fill(0);
    this.level[source] = 0;
    this.g.setValue(source, 0);
    const queue = [source];
    for (let i = 0; i < queue.length; i++) { // the list grows while it is being read: it is the queue
      const u = queue[i];
      if (this.level[sink] !== -1) {
        break;
      }
      for (const k of this.touching[u]) {
        const v = this.otherEnd(k, u);
        if (this.room(k, u) > 0 && this.level[v] === -1 && this.level[sink] === -1) {
          this.g.inspect(this.tail[k], this.head[k]);
          this.level[v] = this.level[u] + 1;
          this.g.setValue(v, this.level[v]);
          queue.push(v);
        }
      }
    }
    for (let u = 0; u < n; u++) {
      if (shown[u] && this.level[u] === -1) {
        this.g.setValue(u, null); // reached in the last phase, out of reach now
      }
    }
    return this.level[sink] !== -1;
  }

  /**
   * Depth-first search: send up to `limit` from u to the sink along one path that gains a level at every step.
   *
   * Returns how much was sent. An edge that turns out to be useless is never looked at
   * again in this phase, because the node's pointer has moved past it.
   */
  send(u: number, sink: number, limit: number): number {
    if (u === sink) {
      this.t.set('bottleneck', limit);
      return limit;
    }
    this.t.enter('send', { node: this.g.label(u), limit });
    while (this.nextEdge[u] < this.touching[u].length) {
      const k = this.touching[u][this.nextEdge[u]];
      const v = this.otherEnd(k, u);
      if (this.room(k, u) > 0 && this.level[v] === this.level[u] + 1 && !this.deadEnd[v]) {
        this.g.markEdge(this.tail[k], this.head[k], 'path');
        const sent = this.send(v, sink, Math.min(limit, this.room(k, u)));
        if (sent > 0) {
          this.push(k, u, sent);
          this.t.exit();
          return sent; // the pointer stays: this edge may have room for the next path too
        }
        this.show(k);
        if (!this.explained) {
          this.explained = true;
          this.t.note(
            `Nothing more can leave ${this.g.label(v)} in this phase. ${this.g.label(u)}'s pointer moves on, ` +
              `so the phase never tries ${this.g.label(this.tail[k])} → ${this.g.label(this.head[k])} again`,
          );
        }
      }
      this.nextEdge[u] += 1;
    }
    if (this.level[u] > 0) {
      this.deadEnd[u] = true; // nothing more can leave u in this phase
      this.g.markNode(u, 'rejected');
    }
    this.t.exit();
    return 0;
  }

  /** Send `amount` more out of u along edge k. Against the edge's direction, that removes flow. */
  private push(k: number, u: number, amount: number): void {
    if (this.tail[k] !== u) {
      this.t.note(
        `The path runs backwards along ${this.g.label(this.tail[k])} → ${this.g.label(this.head[k])}: ` +
          `${amount} of that edge's flow is sent another way`,
      );
    }
    this.flow[k] += this.tail[k] === u ? amount : -amount;
    this.table.set(FLOW, k, this.flow[k]);
    this.show(k);
  }
}

/** Return the value of a maximum flow, the flow on each edge, which nodes are on the source's
 * side of a minimum cut, and the number of phases it took. */
export function maxFlow(g: TracedGraph, t: Tracer, source: number, sink: number): [number, number[], boolean[], number] {
  const net = new FlowNetwork(g, t);
  g.markNode(sink, 'target');
  let total = 0;
  t.set('total flow', 0);
  let everything = 0; // no flow can exceed what leaves the source
  for (let k = 0; k < net.tail.length; k++) {
    if (net.tail[k] === source) {
      everything += net.capacity[k];
    }
  }

  let phases = 0;
  while (net.findLevels(source, sink)) {
    phases += 1;
    t.set('phase', phases);
    // A blocking flow: keep sending along level-gaining paths until none is left.
    let sent = net.send(source, sink, everything);
    while (sent > 0) {
      total += sent;
      t.set('total flow', total);
      sent = net.send(source, sink, everything);
    }
  }

  t.note('The sink has no level: no path with room is left. The nodes with a level are the source\'s side of a minimum cut');
  const sourceSide = Array.from({ length: g.size() }, (_, u) => net.level[u] !== -1);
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
  return [total, net.flow, sourceSide, phases];
}

export function run(input: { graph: GraphSpec; source: number; sink: number }, t: Tracer): void {
  maxFlow(t.graph('g', input.graph), t, input.source, input.sink);
}
