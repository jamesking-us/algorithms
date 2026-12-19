// Borůvka's algorithm: in every round, each component of the forest takes its cheapest edge to another component.
import type { Edge, GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** Return the edges of a minimum spanning forest, in the order they were added, and the number of rounds. */
export function boruvka(g: TracedGraph, t: Tracer): [Edge[], number] {
  const edges = g.edges();
  const leader = Array.from({ length: g.size() }, (_, x) => x); // union-find: follow leader[] upwards to reach a component's root
  const size = new Array<number>(g.size()).fill(1);
  const settled = new Array<boolean>(edges.length).fill(false); // in the forest, or known to have both ends in one component
  const chosen: Edge[] = [];
  let total = 0;
  let components = g.size();
  let rounds = 0;
  t.set('components', components);

  while (components > 1) {
    rounds += 1;
    t.set('round', rounds);
    const cheapest = new Array<number>(g.size()).fill(-1); // for each component's root, its cheapest edge out so far
    const picks = new Array<number>(edges.length).fill(0); // how many components have each edge as their cheapest
    for (let k = 0; k < edges.length; k++) {
      if (settled[k]) {
        continue;
      }
      const { u, v, weight } = edges[k];
      g.inspect(u, v);
      const rootU = find(leader, u);
      const rootV = find(leader, v);
      if (rootU === rootV) {
        settled[k] = true;
        g.markEdge(u, v, 'rejected'); // both ends are in one component now: never useful again
        continue;
      }
      for (const root of [rootU, rootV]) {
        const best = cheapest[root];
        // Edges come in input order, so on equal weights the earlier edge stays: every component breaks ties alike.
        if (best === -1 || weight < edges[best].weight) {
          if (best !== -1) {
            picks[best] -= 1;
            if (picks[best] === 0) {
              g.markEdge(edges[best].u, edges[best].v, 'idle');
            }
          }
          cheapest[root] = k;
          picks[k] += 1;
          if (picks[k] === 1) {
            g.markEdge(u, v, 'frontier');
          }
        }
      }
    }

    if (cheapest.every((best) => best === -1)) {
      t.note(`No edge leaves any component: the graph is in ${components} pieces, and each now has a spanning tree`);
      break;
    }
    for (let root = 0; root < g.size(); root++) {
      const k = cheapest[root];
      if (k === -1) {
        continue;
      }
      const { u, v, weight } = edges[k];
      const rootU = find(leader, u);
      const rootV = find(leader, v);
      if (rootU === rootV) {
        continue; // the component at the other end picked this edge too, and it is already in
      }
      union(leader, size, rootU, rootV);
      settled[k] = true;
      chosen.push(edges[k]);
      g.markEdge(u, v, 'tree');
      total += weight;
      t.set('total weight', total);
      components -= 1;
      t.set('components', components);
    }
  }
  return [chosen, rounds];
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
  boruvka(t.graph('g', input.graph), t);
}
