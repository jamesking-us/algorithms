// k-core decomposition: peel away every node with fewer than k neighbours left, for k = 1, 2, 3, ...; what survives is the k-core.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/**
 * Return the core number of every node: the largest k for which it belongs to the k-core.
 *
 * The k-core is what is left of an undirected graph after nodes with fewer than k neighbours
 * are removed, again and again, until none is left.
 */
export function coreNumbers(g: TracedGraph, cores: TracedGrid, t: Tracer): number[] {
  const n = g.size();
  const degree = new Array<number>(n).fill(0);
  for (const { u, v } of g.edges()) {
    degree[u] += 1;
    degree[v] += 1;
  }
  for (let u = 0; u < n; u++) {
    g.setValue(u, degree[u]);
  }
  const removed = new Array<boolean>(n).fill(false);
  const core = new Array<number>(n).fill(0);
  const peel = t.queue('peel', 'g');
  let remaining = n;
  let k = 0;
  while (remaining > 0) {
    k += 1;
    t.set('k', k);
    const queued = new Array<boolean>(n).fill(false);
    for (let u = 0; u < n; u++) {
      if (!removed[u] && degree[u] < k) {
        queued[u] = true;
        g.markNode(u, 'frontier');
        peel.push(u);
      }
    }
    while (!peel.empty()) {
      const u = peel.pop();
      removed[u] = true;
      remaining -= 1;
      core[u] = k - 1; // u survived into the (k-1)-core but not into the k-core
      cores.set(0, u, core[u]);
      g.setValue(u, null);
      g.markNode(u, 'visited');
      for (const v of g.neighbors(u)) {
        if (!removed[v]) {
          g.markEdge(u, v, 'rejected');
          degree[v] -= 1;
          g.setValue(v, degree[v]);
          if (degree[v] < k && !queued[v]) {
            queued[v] = true;
            g.markNode(v, 'frontier');
            peel.push(v);
          }
        }
      }
    }
  }

  let innermost = 0;
  for (let u = 0; u < n; u++) {
    innermost = Math.max(innermost, core[u]);
  }
  t.note(`The innermost core is the ${innermost}-core: every node in it has at least ${innermost} neighbours in it`);
  for (let u = 0; u < n; u++) {
    if (core[u] === innermost) {
      g.markNode(u, 'target');
    }
  }
  for (const { u, v } of g.edges()) {
    if (core[u] === innermost && core[v] === innermost) {
      g.markEdge(u, v, 'target');
    }
  }
  return core;
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  t.legend('frontier', 'To peel');
  t.legend('visited', 'Peeled');
  t.legend('rejected', 'Removed');
  t.legend('target', 'Innermost core');
  const g = t.graph('g', input.graph);
  const labels: string[] = [];
  for (let u = 0; u < g.size(); u++) {
    labels.push(g.label(u));
  }
  const cores = t.table('cores', ['core'], labels);
  coreNumbers(g, cores, t);
}
