// Deadlock detection: when every resource has a single instance, the processes are deadlocked
// exactly when the wait-for graph has a cycle. Build that graph from the resource-allocation graph,
// then search it depth first for a cycle.
import type { GraphSpec, TracedGraph, TracedList, Tracer } from '#algoviz';

const UNSEEN = 0;
const ON_PATH = 1;
const FINISHED = 2;

/** In the resource-allocation graph an edge P -> R is a request and R -> Q an assignment.
 * P waits for Q when it requests a resource that Q holds. Return the wait-for edges and, for
 * each, the resource it goes through. */
function waitForEdges(rag: TracedGraph, processes: number): [number[][], number[]] {
  const edges: number[][] = [];
  const via: number[] = [];
  for (let p = 0; p < processes; p++) {
    for (const r of rag.neighbors(p)) {
      // p requests r
      for (const q of rag.neighbors(r)) {
        // r is held by q
        if (!edges.some((e) => e[0] === p && e[1] === q)) {
          edges.push([p, q]);
          via.push(r);
        }
      }
    }
  }
  return [edges, via];
}

/** Return the processes on one cycle of the wait-for graph, in the order they wait for one
 * another, or an empty list if there is no cycle. */
function findDeadlock(g: TracedGraph, t: Tracer): number[] {
  const state: number[] = new Array<number>(g.size()).fill(UNSEEN);
  const parent: number[] = new Array<number>(g.size()).fill(-1);
  const cycle = t.list('deadlocked', 'wait-for');
  for (let start = 0; start < g.size(); start++) {
    if (state[start] === UNSEEN && visit(g, t, start, state, parent, cycle)) {
      break;
    }
  }
  return cycle.toArray();
}

/** Follow everything u waits for. Return true as soon as a cycle has been found. */
function visit(g: TracedGraph, t: Tracer, u: number, state: number[], parent: number[], cycle: TracedList<number>): boolean {
  t.enter('visit', { process: g.label(u) });
  state[u] = ON_PATH;
  g.markNode(u, 'active');
  let found = false;
  for (const v of g.neighbors(u)) {
    if (state[v] === ON_PATH) {
      recordCycle(g, u, v, parent, cycle); // v waits, through the path, for u, and u waits for v
      found = true;
    } else if (state[v] === UNSEEN) {
      parent[v] = u;
      g.markEdge(u, v, 'tree');
      found = visit(g, t, v, state, parent, cycle);
    } else {
      g.markEdge(u, v, 'rejected'); // v is finished: nothing it waits for leads back here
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

/** Detect a deadlock among the first `processes` nodes of the resource-allocation graph. */
function detect(graph: GraphSpec, processes: number, t: Tracer): number[] {
  const rag = t.graph('resources', graph);
  const [edges, via] = waitForEdges(rag, processes);
  const waitFor = t.graph('wait-for', { directed: true, nodes: graph.nodes.slice(0, processes), edges });
  const cycle = findDeadlock(waitFor, t);
  if (cycle.length === 0) {
    t.note('Every process finished without waiting, through others, for itself: no deadlock');
    return cycle;
  }
  const names = cycle.map((p) => waitFor.label(p)).join(', ');
  t.note(`${names} wait for one another in a circle: they are deadlocked`);
  cycle.forEach((p, k) => {
    const q = cycle[(k + 1) % cycle.length];
    const r = via[edges.findIndex((e) => e[0] === p && e[1] === q)];
    rag.markNode(p, 'path');
    rag.markNode(r, 'path');
    rag.markEdge(p, r, 'path');
    rag.markEdge(r, q, 'path');
  });
  return cycle;
}

export function run(input: { graph: GraphSpec; processes: number }, t: Tracer): void {
  t.legend('path', 'Deadlocked');
  detect(input.graph, input.processes, t);
}
