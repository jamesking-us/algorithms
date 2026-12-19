// Breadth-first search: visit nodes in order of their distance from the source.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** Return the number of edges on a shortest path from source to each node (-1 if none). */
export function breadthFirstSearch(g: TracedGraph, t: Tracer, source: number): number[] {
  const dist = new Array<number>(g.size()).fill(-1);
  const queue = t.queue('queue', 'g');

  dist[source] = 0;
  g.setValue(source, 0);
  g.markNode(source, 'frontier');
  queue.push(source);

  while (!queue.empty()) {
    const u = queue.pop();
    g.markNode(u, 'active');
    for (const v of g.neighbors(u)) {
      if (dist[v] === -1) {
        dist[v] = dist[u] + 1;
        g.setValue(v, dist[v]);
        g.markEdge(u, v, 'tree');
        g.markNode(v, 'frontier');
        queue.push(v);
      }
    }
    g.markNode(u, 'visited');
  }
  return dist;
}

export function run(input: { graph: GraphSpec; source: number }, t: Tracer): void {
  breadthFirstSearch(t.graph('g', input.graph), t, input.source);
}
