// Shortest paths in a DAG: put the nodes in topological order, then relax every edge once, in that order.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

const INFINITY = Infinity;

/** Kahn's algorithm: return the nodes in an order where every edge points forward. */
function topologicalOrder(g: TracedGraph, t: Tracer): number[] {
  const indegree = new Array<number>(g.size()).fill(0);
  for (const { v } of g.edges()) {
    indegree[v] += 1;
  }
  const ready = t.queue('ready', 'g');
  const order = t.list('order', 'g');
  for (let u = 0; u < g.size(); u++) {
    if (indegree[u] === 0) {
      ready.push(u);
    }
  }
  while (!ready.empty()) {
    const u = ready.pop();
    order.append(u);
    g.markNode(u, 'visited');
    for (const v of g.neighbors(u)) {
      indegree[v] -= 1;
      if (indegree[v] === 0) {
        ready.push(v);
      }
    }
  }
  return order.toArray();
}

/**
 * Return the cost of the cheapest route from source to each node (infinity if none).
 *
 * With `longest`, return the cost of the dearest route instead (minus infinity if none).
 * Edge weights may be negative; the graph must have no cycle.
 */
export function dagShortestPaths(g: TracedGraph, t: Tracer, source: number, longest: boolean = false): number[] {
  const order = topologicalOrder(g, t);
  if (longest) {
    t.note('Every edge points forward in this order. One pass keeps the larger candidate at each node: the longest routes');
  } else {
    t.note('Every edge points forward in this order, so one pass relaxes each edge after its tail is final');
  }
  const unreached = longest ? -INFINITY : INFINITY;
  const dist = new Array<number>(g.size()).fill(unreached);
  const parent = new Array<number>(g.size()).fill(-1);
  dist[source] = 0;
  g.setValue(source, 0);

  for (const u of order) {
    if (dist[u] === unreached) {
      g.markNode(u, 'rejected'); // no route from the source reaches u
      continue;
    }
    g.markNode(u, 'active');
    for (const v of g.neighbors(u)) {
      const candidate = dist[u] + g.weight(u, v);
      const better = longest ? candidate > dist[v] : candidate < dist[v];
      if (better) {
        if (parent[v] !== -1) {
          g.markEdge(parent[v], v, 'idle');
        }
        dist[v] = candidate;
        parent[v] = u;
        g.setValue(v, candidate);
        g.markEdge(u, v, 'tree');
      }
    }
    g.markNode(u, 'done');
  }
  return dist;
}

export function run(input: { graph: GraphSpec; source: number; longest: boolean }, t: Tracer): void {
  dagShortestPaths(t.graph('g', input.graph), t, input.source, input.longest);
}
