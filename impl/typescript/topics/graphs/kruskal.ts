// Kruskal's algorithm: build a minimum spanning tree from the cheapest edges that close no cycle.
import type { Edge, GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** Return the edges of a minimum spanning forest, in the order they were chosen. */
export function kruskal(g: TracedGraph, t: Tracer): Edge[] {
  const edges = g.edges();
  // ties keep input order
  const byWeight = edges.map((_, k) => k).sort((a, b) => edges[a].weight - edges[b].weight || a - b);
  const leader = Array.from({ length: g.size() }, (_, x) => x); // union-find: follow leader[] upwards to reach a tree's root
  const size = new Array<number>(g.size()).fill(1);
  const chosen: Edge[] = [];
  let total = 0;

  for (const k of byWeight) {
    const { u, v, weight } = edges[k];
    g.inspect(u, v);
    const rootU = find(leader, u);
    const rootV = find(leader, v);
    if (rootU === rootV) {
      g.markEdge(u, v, 'rejected'); // u and v are already joined: this edge would close a cycle
      continue;
    }
    union(leader, size, rootU, rootV);
    chosen.push(edges[k]);
    g.markEdge(u, v, 'tree');
    total += weight;
    t.set('total weight', total);
  }
  return chosen;
}

/** Return the root of x's tree, pointing everything on the way straight at it. */
function find(leader: number[], x: number): number {
  if (leader[x] !== x) {
    leader[x] = find(leader, leader[x]);
  }
  return leader[x];
}

/** Join the trees rooted at a and b, hanging the smaller under the larger. */
function union(leader: number[], size: number[], a: number, b: number): void {
  if (size[a] < size[b]) {
    [a, b] = [b, a];
  }
  leader[b] = a;
  size[a] += size[b];
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  kruskal(t.graph('g', input.graph), t);
}
