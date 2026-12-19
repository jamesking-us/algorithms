// Cycle detection in a directed graph: depth-first search that watches its own path.
import type { GraphSpec, TracedGraph, TracedList, Tracer } from '#algoviz';

const UNSEEN = 0;
const ON_PATH = 1;
const FINISHED = 2;

/** Return the nodes of one cycle, in the order the edges run, or an empty list if there is none. */
export function findCycle(g: TracedGraph, t: Tracer): number[] {
  const state = new Array<number>(g.size()).fill(UNSEEN);
  const parent = new Array<number>(g.size()).fill(-1);
  const cycle = t.list('cycle', 'g');

  for (let start = 0; start < g.size(); start++) {
    if (state[start] === UNSEEN && visit(g, t, start, state, parent, cycle)) {
      break;
    }
  }
  if (cycle.empty()) {
    t.note('Every node finished without an edge back to the current path: no cycle');
  }
  return cycle.toArray();
}

/** Explore everything reachable from u. Return true as soon as a cycle has been found. */
function visit(g: TracedGraph, t: Tracer, u: number, state: number[], parent: number[], cycle: TracedList<number>): boolean {
  t.enter('visit', { node: g.label(u) });
  state[u] = ON_PATH;
  g.markNode(u, 'active');
  let found = false;
  for (const v of g.neighbors(u)) {
    if (state[v] === ON_PATH) {
      recordCycle(g, u, v, parent, cycle); // v leads to u, and u -> v closes the loop
      found = true;
    } else if (state[v] === UNSEEN) {
      parent[v] = u;
      g.markEdge(u, v, 'tree');
      found = visit(g, t, v, state, parent, cycle);
    } else {
      g.markEdge(u, v, 'rejected'); // v is finished: nothing beyond it leads back here
    }
    if (found) {
      break;
    }
  }
  if (!found) {
    state[u] = FINISHED;
    g.markNode(u, 'visited');
  }
  t.exit();
  return found;
}

/** The cycle is the path from v down to u, followed by the edge u -> v. */
function recordCycle(g: TracedGraph, u: number, v: number, parent: number[], cycle: TracedList<number>): void {
  const nodes = [u];
  while (nodes[nodes.length - 1] !== v) {
    nodes.push(parent[nodes[nodes.length - 1]]);
  }
  nodes.reverse();
  nodes.forEach((node, k) => {
    cycle.append(node);
    g.markNode(node, 'path');
    g.markEdge(node, nodes[(k + 1) % nodes.length], 'path');
  });
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  findCycle(t.graph('g', input.graph), t);
}
