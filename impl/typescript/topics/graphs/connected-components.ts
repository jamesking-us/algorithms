// Connected components: split an undirected graph into its separate pieces.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** Return the component number of each node. Components are numbered from 1 as they are found. */
export function connectedComponents(g: TracedGraph, t: Tracer): number[] {
  const component = new Array<number>(g.size()).fill(0); // 0 means not reached yet
  let count = 0;
  const queue = t.queue('queue', 'g');

  for (let start = 0; start < g.size(); start++) {
    if (component[start] !== 0) {
      continue; // already part of an earlier component
    }
    count += 1;
    t.set('components', count);
    component[start] = count;
    g.setValue(start, count);
    g.markNode(start, 'frontier');
    queue.push(start);

    while (!queue.empty()) {
      const u = queue.pop();
      g.markNode(u, 'active');
      for (const v of g.neighbors(u)) {
        if (component[v] === 0) {
          component[v] = count;
          g.setValue(v, count);
          g.markEdge(u, v, 'tree');
          g.markNode(v, 'frontier');
          queue.push(v);
        }
      }
      g.markNode(u, 'visited');
    }
  }
  return component;
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  connectedComponents(t.graph('g', input.graph), t);
}
