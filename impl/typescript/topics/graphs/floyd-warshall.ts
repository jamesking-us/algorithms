// Floyd-Warshall: shortest distances between every pair of nodes, allowing one more stopover at a time.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** Return the length of a shortest route from each node to each node (null if there is none). */
export function floydWarshall(g: TracedGraph, t: Tracer): (number | null)[][] {
  const n = g.size();
  const labels = Array.from({ length: n }, (_, u) => g.label(u));
  const dist = t.table('dist', labels, labels); // row: from, column: to
  // known[i][j]: some route from i to j has been found
  const known = Array.from({ length: n }, () => new Array<boolean>(n).fill(false));

  for (let u = 0; u < n; u++) {
    for (let v = 0; v < n; v++) {
      if (u === v) {
        known[u][u] = true;
        dist.set(u, u, 0);
      } else {
        dist.setText(u, v, '∞'); // no route known yet
      }
    }
  }
  for (const { u, v, weight } of g.edges()) {
    shorten(dist, known, u, v, Math.trunc(weight));
    if (!g.directed) {
      shorten(dist, known, v, u, Math.trunc(weight));
    }
  }

  for (let k = 0; k < n; k++) {
    g.markNode(k, 'active'); // from now on routes may also pass through k
    for (let i = 0; i < n; i++) {
      if (i === k || !known[i][k]) {
        continue; // no route from i to k, so none from i through k
      }
      const toK = dist.get(i, k);
      for (let j = 0; j < n; j++) {
        if (j === k || !known[k][j]) {
          continue;
        }
        const fromK = dist.get(k, j);
        shorten(dist, known, i, j, toK + fromK);
      }
    }
    g.markNode(k, 'visited');
  }

  return Array.from({ length: n }, (_, i) => Array.from({ length: n }, (_, j) => (known[i][j] ? dist.value(i, j) : null)));
}

/** Record a route from i to j of this length if it beats the best one known. */
function shorten(dist: TracedGrid, known: boolean[][], i: number, j: number, length: number): void {
  if (!known[i][j] || length < dist.value(i, j)) {
    known[i][j] = true;
    dist.set(i, j, length);
  }
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  floydWarshall(t.graph('g', input.graph), t);
}
