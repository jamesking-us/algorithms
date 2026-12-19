// Tree diameter: the longest path in a tree, found with two searches. The node farthest from anywhere is one end of it.
import type { GraphSpec, TracedGraph, TracedQueue, Tracer } from '#algoviz';

/**
 * Breadth-first search of the tree from start, adding up edge weights along the way.
 *
 * Returns the farthest node (the first in node order if several tie), every node's distance and
 * every node's parent on its path from start. In a tree each node has exactly one such path, so
 * the first distance found for a node is its only one.
 */
function farthest(g: TracedGraph, queue: TracedQueue<number>, start: number): [number, number[], number[]] {
  const n = g.size();
  const distance = new Array<number>(n).fill(-1);
  const parent = new Array<number>(n).fill(-1);
  distance[start] = 0;
  g.setValue(start, 0);
  g.markNode(start, 'pivot');
  queue.push(start);
  while (!queue.empty()) {
    const u = queue.pop();
    if (u !== start) {
      g.markNode(u, 'visited');
    }
    for (const v of g.neighbors(u)) {
      if (distance[v] === -1) {
        distance[v] = distance[u] + g.weight(u, v);
        parent[v] = u;
        g.setValue(v, distance[v]);
        g.markEdge(u, v, 'tree');
        g.markNode(v, 'frontier');
        queue.push(v);
      }
    }
  }
  let far = start;
  for (let v = 0; v < n; v++) {
    if (distance[v] > distance[far]) {
      far = v;
    }
  }
  g.markNode(far, 'target');
  return [far, distance, parent];
}

/** Return the length of the longest path in the tree and the path itself, as a list of nodes. */
export function treeDiameter(g: TracedGraph, t: Tracer, start: number): [number, number[]] {
  const queue = t.queue('queue', 'g');
  const [end, , firstParent] = farthest(g, queue, start);
  t.note(`${g.label(end)} is farthest from ${g.label(start)}, so it is one end of a longest path. Search again from ${g.label(end)}`);
  for (let v = 0; v < g.size(); v++) {
    g.setValue(v, null);
    if (v !== end) {
      g.markNode(v, 'idle');
    }
    if (firstParent[v] !== -1) {
      g.markEdge(firstParent[v], v, 'idle');
    }
  }

  const [other, distance, parent] = farthest(g, queue, end);
  const path = [other];
  g.markNode(other, 'path');
  while (path[path.length - 1] !== end) {
    const v = path[path.length - 1];
    g.markEdge(parent[v], v, 'path');
    g.markNode(parent[v], 'path');
    path.push(parent[v]);
  }
  t.set('diameter', distance[other]);
  return [distance[other], path];
}

export function run(input: { graph: GraphSpec; start: number }, t: Tracer): void {
  t.legend('pivot', 'Start');
  t.legend('target', 'Farthest');
  treeDiameter(t.graph('g', input.graph), t, input.start);
}
