// Dijkstra's algorithm: cheapest routes from one source when no edge weight is negative.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

const INFINITY = Infinity;

/** Return the cost of the cheapest route from source to each node (infinity if none). */
export function dijkstra(g: TracedGraph, t: Tracer, source: number): number[] {
  const dist = new Array<number>(g.size()).fill(INFINITY);
  const parent = new Array<number>(g.size()).fill(-1);
  const done = new Array<boolean>(g.size()).fill(false);
  const frontier = t.priorityQueue('frontier', 'g');

  dist[source] = 0;
  g.setValue(source, 0);
  g.markNode(source, 'frontier');
  frontier.push(source, 0);

  while (!frontier.empty()) {
    const u = frontier.pop();
    if (done[u]) {
      continue; // a stale entry: u was settled earlier by a cheaper route
    }
    done[u] = true;
    g.markNode(u, 'active');
    for (const v of g.neighbors(u)) {
      const candidate = dist[u] + g.weight(u, v);
      if (candidate < dist[v]) {
        if (parent[v] !== -1) {
          g.markEdge(parent[v], v, 'idle');
        }
        dist[v] = candidate;
        parent[v] = u;
        g.setValue(v, candidate);
        g.markEdge(u, v, 'tree');
        g.markNode(v, 'frontier');
        frontier.push(v, candidate);
      }
    }
    g.markNode(u, 'done');
  }
  return dist;
}

export function run(input: { graph: GraphSpec; source: number }, t: Tracer): void {
  dijkstra(t.graph('g', input.graph), t, input.source);
}
