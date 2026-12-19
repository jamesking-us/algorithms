// Bellman-Ford: cheapest routes from one source when edge weights may be negative.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

const INFINITY = Infinity;

/** Return the cost of the cheapest route from source to each node (infinity if none),
 * or null if a negative cycle can be reached from source. */
export function bellmanFord(g: TracedGraph, t: Tracer, source: number): number[] | null {
  const n = g.size();
  const dist = new Array<number>(n).fill(INFINITY);
  const parent = new Array<number>(n).fill(-1);

  dist[source] = 0;
  g.setValue(source, 0);
  g.markNode(source, 'frontier');

  for (let number = 1; number < n + 1; number++) {
    t.set('pass', number);
    let improved = false;
    for (const { u, v, weight } of g.edges()) {
      g.inspect(u, v);
      if (dist[u] + weight < dist[v]) {
        if (number === n) {
          // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
          parent[v] = u;
          markNegativeCycle(g, v, parent);
          t.note('Negative cycle: every trip round it lowers the cost, so no cheapest route exists');
          return null;
        }
        if (dist[v] === INFINITY) {
          g.markNode(v, 'frontier');
        }
        if (parent[v] !== u) {
          if (parent[v] !== -1) {
            g.markEdge(parent[v], v, 'idle');
          }
          g.markEdge(u, v, 'tree');
          parent[v] = u;
        }
        dist[v] = dist[u] + weight;
        g.setValue(v, dist[v]);
        improved = true;
      }
    }
    if (!improved) {
      break; // a whole pass changed nothing, so no later pass can either
    }
  }

  for (let v = 0; v < n; v++) {
    if (dist[v] < INFINITY) {
      g.markNode(v, 'done');
    }
  }
  return dist;
}

/** Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle. */
function markNegativeCycle(g: TracedGraph, v: number, parent: number[]): void {
  let start = v;
  for (let step = 0; step < g.size(); step++) {
    start = parent[start];
  }
  let node = start;
  while (true) {
    g.markNode(node, 'path');
    g.markEdge(parent[node], node, 'path');
    node = parent[node];
    if (node === start) {
      break;
    }
  }
}

export function run(input: { graph: GraphSpec; source: number }, t: Tracer): void {
  bellmanFord(t.graph('g', input.graph), t, input.source);
}
