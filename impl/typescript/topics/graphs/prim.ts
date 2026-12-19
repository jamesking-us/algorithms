// Prim's algorithm: grow a minimum spanning tree outwards from one node.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

const INFINITY = Infinity;

/**
 * Return each node's parent in a minimum spanning tree of start's component.
 *
 * The tree's edges are (parent[v], v). The start node and unreachable nodes have parent -1.
 */
export function prim(g: TracedGraph, t: Tracer, start: number): number[] {
  const cost = new Array<number>(g.size()).fill(INFINITY); // the cheapest known edge joining each node to the tree
  const parent = new Array<number>(g.size()).fill(-1);
  const inTree = new Array<boolean>(g.size()).fill(false);
  const frontier = t.priorityQueue('frontier', 'g');
  let total = 0;

  cost[start] = 0;
  g.setValue(start, 0);
  g.markNode(start, 'frontier');
  frontier.push(start, 0);

  while (!frontier.empty()) {
    const u = frontier.pop();
    if (inTree[u]) {
      continue; // a stale entry: u joined the tree earlier by a cheaper edge
    }
    inTree[u] = true;
    g.markNode(u, 'active');
    if (parent[u] !== -1) {
      g.markEdge(parent[u], u, 'tree');
      total += cost[u];
      t.set('total weight', total);
    }
    for (const v of g.neighbors(u)) {
      const weight = g.weight(u, v);
      if (!inTree[v] && weight < cost[v]) {
        cost[v] = weight;
        parent[v] = u;
        g.setValue(v, weight);
        g.markNode(v, 'frontier');
        frontier.push(v, weight);
      }
    }
    g.markNode(u, 'done');
  }
  return parent;
}

export function run(input: { graph: GraphSpec; start: number }, t: Tracer): void {
  prim(t.graph('g', input.graph), t, input.start);
}
