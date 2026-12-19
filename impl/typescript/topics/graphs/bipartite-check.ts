// Bipartite check: try to split the nodes into two sides so that every edge crosses between them.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/**
 * Return [side, cycle]. If the graph is bipartite, side[u] is 0 or 1 and cycle is empty.
 *
 * Otherwise cycle lists the nodes of a cycle of odd length, which proves that no split exists.
 */
export function bipartiteCheck(g: TracedGraph, t: Tracer): [number[], number[]] {
  const side = new Array<number>(g.size()).fill(-1);
  const parent = new Array<number>(g.size()).fill(-1);
  const queue = t.queue('queue', 'g');

  for (let start = 0; start < g.size(); start++) {
    if (side[start] !== -1) {
      continue; // already coloured as part of an earlier component
    }
    side[start] = 0;
    g.setValue(start, 0);
    g.markNode(start, 'frontier');
    queue.push(start);
    while (!queue.empty()) {
      const u = queue.pop();
      g.markNode(u, 'active');
      for (const v of g.neighbors(u)) {
        if (side[v] === -1) {
          side[v] = 1 - side[u]; // a neighbour must go on the other side
          parent[v] = u;
          g.setValue(v, side[v]);
          g.markEdge(u, v, 'tree');
          g.markNode(v, 'frontier');
          queue.push(v);
        } else if (side[v] === side[u]) {
          const cycle = oddCycle(g, parent, u, v);
          t.note(`${g.label(u)} and ${g.label(v)} are joined but on the same side: not bipartite`);
          return [side, cycle];
        }
      }
      g.markNode(u, 'visited');
    }
  }

  t.note('Every edge joins side 0 to side 1: the graph is bipartite');
  return [side, []];
}

/** Two nodes on the same side are at the same depth: climb from both until the climbs meet. */
function oddCycle(g: TracedGraph, parent: number[], u: number, v: number): number[] {
  const upFromU = [u];
  const upFromV = [v];
  g.markEdge(u, v, 'path');
  while (u !== v) {
    g.markEdge(u, parent[u], 'path');
    g.markEdge(v, parent[v], 'path');
    u = parent[u];
    v = parent[v];
    upFromU.push(u);
    upFromV.push(v);
  }
  return [...upFromU, ...upFromV.slice(0, -1).reverse()];
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  bipartiteCheck(t.graph('g', input.graph), t);
}
