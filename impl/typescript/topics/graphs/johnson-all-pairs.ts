// Johnson's algorithm: all-pairs shortest paths on a sparse graph, by making every weight non-negative and running Dijkstra from each node.
import type { GraphSpec, TracedGraph, TracedPriorityQueue, Tracer } from '#algoviz';

const W = 0; // the two rows of the weights table
const NEW_W = 1;

type GraphNode = GraphSpec['nodes'][number];

/**
 * Bellman-Ford from the new node q: return h, the cost of the cheapest route from q to each node.
 *
 * Returns null if the graph has a negative cycle. q reaches every node, so every h is known.
 */
function potentials(g: TracedGraph, t: Tracer, q: number): number[] | null {
  const n = g.size();
  const h = new Array<number>(n).fill(0);
  const reached = new Array<boolean>(n).fill(false);
  const parent = new Array<number>(n).fill(-1);
  reached[q] = true;
  g.setValue(q, 0);
  g.markNode(q, 'active');

  for (let number = 1; number < n + 1; number++) {
    t.set('pass', number);
    let improved = false;
    for (const { u, v, weight } of g.edges()) {
      g.inspect(u, v);
      if (reached[u] && (!reached[v] || h[u] + weight < h[v])) {
        parent[v] = u;
        if (number === n) {
          // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
          markNegativeCycle(g, v, parent);
          t.note('Negative cycle: every trip round it lowers the cost, so shortest paths do not exist');
          return null;
        }
        reached[v] = true;
        h[v] = h[u] + Math.trunc(weight);
        g.setValue(v, h[v]);
        improved = true;
      }
    }
    if (!improved) {
      break; // a whole pass changed nothing, so no later pass can either
    }
  }
  g.markNode(q, 'rejected'); // q has done its work
  return h;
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

/**
 * Return the cost of the cheapest route from source to each node, or -1 where there is none.
 *
 * No weight may be negative.
 */
function dijkstra(g: TracedGraph, frontier: TracedPriorityQueue<number>, source: number): number[] {
  const dist = new Array<number>(g.size()).fill(-1);
  const done = new Array<boolean>(g.size()).fill(false);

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
      const candidate = dist[u] + Math.trunc(g.weight(u, v));
      if (dist[v] === -1 || candidate < dist[v]) {
        dist[v] = candidate;
        g.setValue(v, candidate);
        g.markNode(v, 'frontier');
        frontier.push(v, candidate);
      }
    }
    g.markNode(u, 'done');
  }
  return dist;
}

/**
 * Return the cost of the cheapest route from each node to each node (null where there is none).
 *
 * `graph` is a directed graph in the standard input shape; its weights may be negative.
 * Returns null if it has a negative cycle.
 */
export function johnson(graph: GraphSpec, newNode: GraphNode, t: Tracer): (number | null)[][] | null {
  const n = graph.nodes.length;
  const edges: [number, number, number][] = graph.edges.map(([u, v, weight]) => [
    Math.trunc(u),
    Math.trunc(v),
    Math.trunc(weight),
  ]);

  // 1. Add a node with an edge of weight 0 to every other node, and measure from it.
  const g = t.graph('g', withNewNode(graph, newNode));
  const h = potentials(g, t, n);
  if (h === null) {
    return null;
  }

  // 2. Reweight: an edge u → v gains h(u) and loses h(v). No weight is negative afterwards.
  if (h.slice(0, n).every((value) => value === 0)) {
    t.note('No edge is negative, so every h is 0 and reweighting changes nothing');
  }
  const weights = t.table(
    'weights',
    ['w', 'w\''],
    edges.map(([u, v]) => `${g.label(u)}→${g.label(v)}`),
  );
  const newEdges: number[][] = [];
  edges.forEach(([u, v, weight], k) => {
    weights.set(W, k, weight);
    weights.set(NEW_W, k, weight + h[u] - h[v]);
    newEdges.push([u, v, weight + h[u] - h[v]]);
  });
  const reweighted = t.graph('reweighted', { directed: true, nodes: graph.nodes, edges: newEdges });

  // 3. Dijkstra from every node of the reweighted graph, and take the change back out of each distance.
  const frontier = t.priorityQueue('frontier', 'reweighted');
  const labels = Array.from({ length: n }, (_, v) => g.label(v));
  const dist = t.table('dist', labels, labels); // row: from, column: to
  const result: (number | null)[][] = Array.from({ length: n }, () => new Array<number | null>(n).fill(null));
  const shown = new Array<boolean>(n).fill(false);
  for (let source = 0; source < n; source++) {
    t.set('source', labels[source]);
    if (source === 1) {
      t.note('The other sources run Dijkstra in the same way: from here on only its results are shown');
    }
    if (source >= 1) {
      t.pause();
    }
    const reached = dijkstra(reweighted, frontier, source);
    if (source >= 1) {
      t.resume();
      for (let v = 0; v < n; v++) {
        if (reached[v] !== -1) {
          reweighted.setValue(v, reached[v]);
          if (!shown[v]) {
            reweighted.markNode(v, 'done');
          }
        } else if (shown[v]) {
          reweighted.setValue(v, null);
          reweighted.markNode(v, 'idle');
        }
      }
    }
    if (source === 0) {
      t.note(
        'Every route from u to v changed by the same amount, h(u) − h(v). ' +
          'Take it back out: distance = reweighted distance − h(u) + h(v)',
      );
    }
    for (let v = 0; v < n; v++) {
      shown[v] = reached[v] !== -1;
      if (reached[v] !== -1) {
        result[source][v] = reached[v] - h[source] + h[v];
        dist.set(source, v, reached[v] - h[source] + h[v]);
      }
    }
  }
  return result;
}

/** The graph and one more node, which has an edge of weight 0 to every other node. */
function withNewNode(graph: GraphSpec, newNode: GraphNode): GraphSpec {
  const n = graph.nodes.length;
  const spokes = Array.from({ length: n }, (_, v) => [n, v, 0]);
  return { directed: true, nodes: [...graph.nodes, newNode], edges: [...spokes, ...graph.edges] };
}

export function run(input: { graph: GraphSpec; new_node: GraphNode }, t: Tracer): void {
  johnson(input.graph, input.new_node, t);
}
