// Strongly connected components (Kosaraju's algorithm): two depth-first passes.
import type { GraphSpec, TracedGraph, TracedStack, Tracer } from '#algoviz';

/** Return the component number of each node. Components are numbered from 1 as they are found. */
export function stronglyConnectedComponents(g: TracedGraph, t: Tracer): number[] {
  const incoming: number[][] = Array.from({ length: g.size() }, () => []); // the graph with every edge reversed
  for (const { u, v } of g.edges()) {
    incoming[v].push(u);
  }
  const finished = t.stack('finished', 'g');

  t.set('pass', 1);
  const visited = new Array<boolean>(g.size()).fill(false);
  for (let start = 0; start < g.size(); start++) {
    if (!visited[start]) {
      explore(g, t, start, visited, finished);
    }
  }

  t.set('pass', 2);
  const component = new Array<number>(g.size()).fill(0); // 0 means not assigned yet
  let count = 0;
  while (!finished.empty()) {
    const root = finished.pop();
    if (component[root] === 0) {
      count += 1;
      t.set('components', count);
      collect(g, t, root, count, incoming, component);
    }
  }
  return component;
}

/** First pass: ordinary depth-first search that stacks each node at the moment it finishes. */
function explore(g: TracedGraph, t: Tracer, u: number, visited: boolean[], finished: TracedStack<number>): void {
  t.enter('explore', { node: g.label(u) });
  visited[u] = true;
  g.markNode(u, 'active');
  for (const v of g.neighbors(u)) {
    if (!visited[v]) {
      explore(g, t, v, visited, finished);
    }
  }
  g.markNode(u, 'visited');
  finished.push(u);
  t.exit();
}

/** Second pass: walk edges backwards from u, gathering every unassigned node that can reach it. */
function collect(g: TracedGraph, t: Tracer, u: number, number: number, incoming: number[][], component: number[]): void {
  t.enter('collect', { node: g.label(u) });
  component[u] = number;
  g.setValue(u, number);
  g.markNode(u, 'done');
  for (const p of incoming[u]) {
    g.inspect(p, u);
    if (component[p] === 0) {
      g.markEdge(p, u, 'tree');
      collect(g, t, p, number, incoming, component);
    } else if (component[p] !== number) {
      g.markEdge(p, u, 'rejected'); // p is in an earlier component: this edge runs between two
    }
  }
  t.exit();
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  stronglyConnectedComponents(t.graph('g', input.graph), t);
}
