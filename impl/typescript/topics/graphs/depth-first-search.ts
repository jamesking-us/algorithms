// Depth-first search: follow one route as far as it goes, then back up and try the next.
import type { GraphSpec, TracedGraph, TracedList, Tracer } from '#algoviz';

/** Return the nodes that can be reached from source, in the order they were discovered. */
export function depthFirstSearch(g: TracedGraph, t: Tracer, source: number): number[] {
  const visited = new Array<boolean>(g.size()).fill(false);
  const order = t.list('order', 'g');
  visit(g, t, source, visited, order);
  return order.toArray();
}

function visit(g: TracedGraph, t: Tracer, u: number, visited: boolean[], order: TracedList<number>): void {
  t.enter('visit', { node: g.label(u) });
  visited[u] = true;
  order.append(u);
  g.setValue(u, order.size());
  g.markNode(u, 'active');
  for (const v of g.neighbors(u)) {
    if (!visited[v]) {
      g.markEdge(u, v, 'tree');
      visit(g, t, v, visited, order);
    }
  }
  g.markNode(u, 'visited');
  t.exit();
}

export function run(input: { graph: GraphSpec; source: number }, t: Tracer): void {
  depthFirstSearch(t.graph('g', input.graph), t, input.source);
}
