// Shortest Path Faster Algorithm: Bellman-Ford that relaxes only the edges out of nodes whose cost just went down.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

const INFINITY = Infinity;

/** Return the cost of the cheapest route from source to each node (infinity if none),
 * or null if a negative cycle can be reached from source. */
export function spfa(g: TracedGraph, t: Tracer, source: number): number[] | null {
  const n = g.size();
  const dist = new Array<number>(n).fill(INFINITY);
  const parent = new Array<number>(n).fill(-1);
  const edgesOnRoute = new Array<number>(n).fill(0); // how many edges the route that set each cost has
  const hops = t.table(
    'hops',
    ['edges'],
    Array.from({ length: n }, (_, u) => g.label(u)),
  );
  const queue = t.queue('queue', 'g');
  const waiting = new Array<boolean>(n).fill(false); // whether the node is in the queue

  dist[source] = 0;
  g.setValue(source, 0);
  hops.set(0, source, 0);
  g.markNode(source, 'frontier');
  queue.push(source);
  waiting[source] = true;
  let relaxations = 0;

  while (!queue.empty()) {
    const u = queue.pop();
    waiting[u] = false;
    g.markNode(u, 'active');
    for (const v of g.neighbors(u)) {
      const weight = g.weight(u, v);
      if (dist[u] + weight < dist[v]) {
        if (parent[v] !== u) {
          if (parent[v] !== -1) {
            g.markEdge(parent[v], v, 'idle');
          }
          g.markEdge(u, v, 'tree');
          parent[v] = u;
        }
        dist[v] = dist[u] + weight;
        g.setValue(v, dist[v]);
        edgesOnRoute[v] = edgesOnRoute[u] + 1;
        hops.set(0, v, edgesOnRoute[v]);
        relaxations += 1;
        t.set('relaxations', relaxations);
        if (edgesOnRoute[v] >= n) {
          // A route with n edges visits some node twice, and going round that cycle made it cheaper.
          markNegativeCycle(g, v, parent);
          t.note('Negative cycle: a route of as many edges as there are nodes got cheaper by going round a loop');
          return null;
        }
        if (!waiting[v]) {
          queue.push(v);
          waiting[v] = true;
          g.markNode(v, 'frontier');
        }
      }
    }
    g.markNode(u, 'visited');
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
  spfa(t.graph('g', input.graph), t, input.source);
}
