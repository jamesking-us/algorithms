// 2-SAT: decide whether clauses of two literals can all hold at once, from the strongly connected components of the implication graph.
import type { GraphSpec, TracedGraph, TracedStack, Tracer } from '#algoviz';

type Literal = GraphSpec['nodes'][number];

/** Literal +i (variable i is true) is node 2(i - 1); literal -i (it is false) is the node after it. */
function node(literal: number): number {
  return 2 * (Math.abs(literal) - 1) + (literal < 0 ? 1 : 0);
}

/** The edges of the implication graph: a clause (a or b) means "not a implies b" and "not b implies a". */
function implications(clauses: [number, number][]): number[][] {
  const edges: number[][] = [];
  for (const [a, b] of clauses) {
    edges.push([node(-a), node(b)]);
    if (a !== b) {
      edges.push([node(-b), node(a)]);
    }
  }
  return edges;
}

/**
 * Return a value for each variable that makes every clause true, or null if there is none.
 *
 * Node 2i of g is variable i, node 2i + 1 its negation, and every edge is an implication.
 */
export function satisfy(g: TracedGraph, t: Tracer): boolean[] | null {
  const component = stronglyConnectedComponents(g, t);
  const values: boolean[] = [];
  for (let i = 0; i < Math.floor(g.size() / 2); i++) {
    const x = 2 * i;
    const notX = 2 * i + 1;
    if (component[x] === component[notX]) {
      g.markNode(x, 'rejected');
      g.markNode(notX, 'rejected');
      t.note(`${g.label(x)} and ${g.label(notX)} are in one component, so each implies the other: no values work`);
      return null;
    }
    // Components are numbered in topological order. Make true the literal whose component comes later:
    // nothing it leads to can lead back to its negation.
    const value = component[x] > component[notX];
    g.markNode(value ? x : notX, 'path');
    g.markNode(value ? notX : x, 'rejected');
    t.set(g.label(x), value ? 'true' : 'false');
    values.push(value);
  }
  return values;
}

/** Kosaraju's algorithm. Returns each node's component, numbered from 1 in topological order. */
function stronglyConnectedComponents(g: TracedGraph, t: Tracer): number[] {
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

/** First pass: depth-first search that stacks each node at the moment it finishes. */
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
    }
  }
  t.exit();
}

/** The clauses written out, such as "(x1 ∨ ¬x2) ∧ (x2 ∨ x3)". */
function formula(literals: Literal[], clauses: [number, number][]): string {
  return clauses.map(([a, b]) => `(${literals[node(a)].label} ∨ ${literals[node(b)].label})`).join(' ∧ ');
}

export function run(input: { literals: Literal[]; clauses: [number, number][] }, t: Tracer): void {
  const literals = input.literals;
  const clauses = input.clauses;
  t.set('formula', formula(literals, clauses));
  const g = t.graph('g', { directed: true, nodes: literals, edges: implications(clauses) });
  satisfy(g, t);
}
