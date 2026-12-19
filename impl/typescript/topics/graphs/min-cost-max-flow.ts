// Minimum-cost maximum flow: keep sending flow along the cheapest path that still has room.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** A directed graph whose edge weights are costs per unit of flow, with a capacity and a flow on each edge. */
class CostNetwork {
  readonly g: TracedGraph;
  readonly tail: number[];
  readonly head: number[];
  readonly cost: number[];
  readonly capacity: number[];
  readonly flow: number[];

  constructor(g: TracedGraph, capacity: number[]) {
    this.g = g;
    this.tail = g.edges().map((e) => e.u);
    this.head = g.edges().map((e) => e.v);
    this.cost = g.edges().map((e) => Math.trunc(e.weight));
    this.capacity = [...capacity];
    this.flow = new Array<number>(this.capacity.length).fill(0);
    for (let k = 0; k < this.capacity.length; k++) {
      g.labelEdge(this.tail[k], this.head[k], `0/${this.capacity[k]} $${this.cost[k]}`);
    }
  }

  /** Write flow/capacity and the cost on edge k, and colour it by how full it is. */
  show(k: number): void {
    this.g.labelEdge(this.tail[k], this.head[k], `${this.flow[k]}/${this.capacity[k]} $${this.cost[k]}`);
    if (this.flow[k] === this.capacity[k]) {
      this.g.markEdge(this.tail[k], this.head[k], 'rejected'); // full: no room left forwards
    } else if (this.flow[k] > 0) {
      this.g.markEdge(this.tail[k], this.head[k], 'visited');
    } else {
      this.g.markEdge(this.tail[k], this.head[k], 'idle');
    }
  }

  /**
   * Bellman-Ford from the source over every direction that has room.
   *
   * Going forwards along an edge costs its cost; going backwards cancels flow and earns the
   * cost back. Returns each node's cost from the source (meaningful where `reached` is set), the
   * edge it was reached by, and the node at the far end of that edge (-1 where there is none).
   */
  cheapestPaths(source: number, reached: boolean[]): [number[], number[], number[]] {
    const n = this.g.size();
    for (let u = 0; u < n; u++) {
      if (reached[u]) {
        reached[u] = false;
        this.g.setValue(u, null);
      }
    }
    const dist = new Array<number>(n).fill(0);
    const via = new Array<number>(n).fill(-1);
    const cameFrom = new Array<number>(n).fill(-1);
    reached[source] = true;
    this.g.setValue(source, 0);
    for (let i = 0; i < n - 1; i++) {
      let changed = false;
      for (let k = 0; k < this.capacity.length; k++) {
        const directions: [number, number, number][] = [
          [this.tail[k], this.head[k], this.cost[k]],
          [this.head[k], this.tail[k], -this.cost[k]],
        ];
        for (const [u, v, price] of directions) {
          const room = u === this.tail[k] ? this.capacity[k] - this.flow[k] : this.flow[k];
          if (room > 0 && reached[u] && (!reached[v] || dist[u] + price < dist[v])) {
            this.g.inspect(this.tail[k], this.head[k]);
            reached[v] = true;
            dist[v] = dist[u] + price;
            via[v] = k;
            cameFrom[v] = u;
            this.g.setValue(v, dist[v]);
            changed = true;
          }
        }
      }
      if (!changed) {
        break;
      }
    }
    return [dist, via, cameFrom];
  }
}

/** Return the value of a maximum flow, the least total cost of any maximum flow, and the flow on each edge. */
export function minCostMaxFlow(g: TracedGraph, t: Tracer, capacity: number[], source: number, sink: number): [number, number, number[]] {
  const net = new CostNetwork(g, capacity);
  g.markNode(sink, 'target');
  let total = 0;
  let spent = 0;
  t.set('total flow', 0);
  t.set('total cost', 0);
  const reached = new Array<boolean>(g.size()).fill(false);

  let [dist, via, cameFrom] = net.cheapestPaths(source, reached);
  while (reached[sink]) {
    // Walk back from the sink: each step is (edge, the node the flow leaves).
    const steps: [number, number][] = [];
    let v = sink;
    while (v !== source) {
      steps.push([via[v], cameFrom[v]]);
      v = cameFrom[v];
    }
    steps.reverse();

    const bottleneck = Math.min(...steps.map(([k, u]) => (u === net.tail[k] ? net.capacity[k] - net.flow[k] : net.flow[k])));
    for (const [k] of steps) {
      g.markEdge(net.tail[k], net.head[k], 'path');
    }
    t.set('path cost', dist[sink]);
    t.set('bottleneck', bottleneck);
    for (const [k, u] of steps) {
      if (net.tail[k] !== u) {
        t.note(
          `The path runs backwards along ${g.label(net.tail[k])} → ${g.label(net.head[k])}: ` +
            `${bottleneck} of that edge's flow is taken off it, and its cost of ${net.cost[k]} a unit is refunded`,
        );
        net.flow[k] -= bottleneck;
      } else {
        net.flow[k] += bottleneck;
      }
      net.show(k);
    }
    total += bottleneck;
    spent += bottleneck * dist[sink];
    t.set('total flow', total);
    t.set('total cost', spent);
    [dist, via, cameFrom] = net.cheapestPaths(source, reached);
  }

  t.note('No path with room is left: the flow is as large as it can be, and no maximum flow costs less');
  return [total, spent, net.flow];
}

export function run(input: { graph: GraphSpec; capacity: number[]; source: number; sink: number }, t: Tracer): void {
  minCostMaxFlow(t.graph('g', input.graph), t, input.capacity, input.source, input.sink);
}
