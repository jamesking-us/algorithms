// Topological sort (Kahn's algorithm): order the nodes so that every edge points forward.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** Return every node in an order that respects the edges, or fewer nodes if there is a cycle. */
export function topologicalSort(g: TracedGraph, t: Tracer): number[] {
  const indegree = new Array<number>(g.size()).fill(0);
  for (const { v } of g.edges()) {
    indegree[v] += 1;
  }
  const ready = t.queue('ready', 'g');
  const order = t.list('order', 'g');

  for (let u = 0; u < g.size(); u++) {
    g.setValue(u, indegree[u]);
    if (indegree[u] === 0) {
      g.markNode(u, 'frontier');
      ready.push(u);
    }
  }

  while (!ready.empty()) {
    const u = ready.pop();
    g.markNode(u, 'active');
    order.append(u);
    for (const v of g.neighbors(u)) {
      indegree[v] -= 1;
      g.setValue(v, indegree[v]);
      if (indegree[v] === 0) {
        g.markNode(v, 'frontier');
        ready.push(v);
      }
    }
    g.markNode(u, 'done');
  }

  if (order.size() < g.size()) {
    for (let u = 0; u < g.size(); u++) {
      if (indegree[u] > 0) {
        g.markNode(u, 'rejected');
      }
    }
    t.note('The nodes that are left wait on each other in a cycle: no order exists');
  }
  return order.toArray();
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  topologicalSort(t.graph('g', input.graph), t);
}
