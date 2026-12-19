// Brandes' algorithm: how often each node lies on the shortest paths between two others, from one breadth-first search per node.
import type { GraphSpec, TracedGraph, TracedGrid, TracedQueue, TracedStack, Tracer } from '#algoviz';

const DISTANCE = 0; // the rows of the table
const PATHS = 1;
const DEPENDENCY = 2;

/**
 * Return the betweenness centrality of every node of an unweighted, undirected graph.
 *
 * The search from each source is shown step by step for the first `shown` sources; for the others
 * only the totals are.
 */
export function betweenness(g: TracedGraph, counts: TracedGrid, t: Tracer, shown: number): number[] {
  const n = g.size();
  const centrality = new Array<number>(n).fill(0.0);
  for (let v = 0; v < n; v++) {
    g.setValue(v, 0);
  }
  const queue = t.queue('queue', 'g');
  const order = t.stack('order', 'g');
  for (let s = 0; s < n; s++) {
    if (s === shown) {
      t.note('The other sources work the same way. From here on only the totals are shown');
      for (let v = 0; v < n; v++) {
        for (const row of [DISTANCE, PATHS, DEPENDENCY]) {
          counts.clear(row, v);
        }
      }
    }
    t.set('source', g.label(s));
    if (s >= shown) {
      t.pause();
    }
    const dependency = singleSource(g, counts, queue, order, s);
    if (s >= shown) {
      t.resume();
    }
    for (let v = 0; v < n; v++) {
      if (v !== s && dependency[v] > 0) {
        centrality[v] += dependency[v];
        g.setValue(v, centrality[v]);
      }
    }
  }
  // Each pair u, v was counted twice: once from u and once from v.
  for (let v = 0; v < n; v++) {
    centrality[v] /= 2;
    g.setValue(v, centrality[v]);
  }
  t.note('Every pair was counted from both ends, so each total is halved');
  let highest = 0.0;
  for (let v = 0; v < n; v++) {
    highest = Math.max(highest, centrality[v]);
  }
  for (let v = 0; v < n; v++) {
    if (highest > 0 && centrality[v] === highest) {
      g.markNode(v, 'target');
    }
  }
  return centrality;
}

/** Breadth-first search from s, then the dependency of s on every node, farthest nodes first. */
function singleSource(g: TracedGraph, counts: TracedGrid, queue: TracedQueue<number>, order: TracedStack<number>, s: number): number[] {
  const n = g.size();
  const distance = new Array<number>(n).fill(-1);
  const paths = new Array<number>(n).fill(0); // the number of shortest paths from s
  const dependency = new Array<number>(n).fill(0.0);
  const before: number[][] = Array.from({ length: n }, () => []); // the nodes just before each node on its shortest paths from s
  for (let v = 0; v < n; v++) {
    counts.clear(DISTANCE, v);
    counts.set(PATHS, v, 0);
    counts.setReal(DEPENDENCY, v, 0.0);
  }

  g.markNode(s, 'pivot');
  distance[s] = 0;
  paths[s] = 1;
  counts.set(DISTANCE, s, 0);
  counts.set(PATHS, s, 1);
  queue.push(s);
  while (!queue.empty()) {
    const v = queue.pop();
    order.push(v);
    if (v !== s) {
      g.markNode(v, 'visited');
    }
    for (const w of g.neighbors(v)) {
      if (distance[w] < 0) {
        distance[w] = distance[v] + 1;
        counts.set(DISTANCE, w, distance[w]);
        g.markNode(w, 'frontier');
        queue.push(w);
      }
      if (distance[w] === distance[v] + 1) {
        paths[w] += paths[v]; // every shortest path to v, extended by the edge to w
        counts.set(PATHS, w, paths[w]);
        before[w].push(v);
        g.markEdge(v, w, 'tree');
      }
    }
  }

  // Farthest first: when w leaves the stack, everything after it on a shortest path has been counted.
  while (!order.empty()) {
    const w = order.pop();
    counts.setReal(DEPENDENCY, w, dependency[w]);
    for (const v of before[w]) {
      dependency[v] += (paths[v] / paths[w]) * (1.0 + dependency[w]);
    }
    if (w !== s) {
      g.markNode(w, 'done');
    }
  }

  for (let v = 0; v < n; v++) {
    g.markNode(v, 'idle');
    for (const w of before[v]) {
      g.markEdge(w, v, 'idle');
    }
  }
  return dependency;
}

export function run(input: { graph: GraphSpec; shown: number }, t: Tracer): void {
  t.legend('pivot', 'Source');
  t.legend('target', 'Most central');
  const g = t.graph('g', input.graph);
  const labels: string[] = [];
  for (let v = 0; v < g.size(); v++) {
    labels.push(g.label(v));
  }
  const counts = t.table('counts', ['distance', 'paths', 'dependency'], labels);
  betweenness(g, counts, t, input.shown);
}
