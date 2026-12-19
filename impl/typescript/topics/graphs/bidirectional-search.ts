// Bidirectional search: breadth-first search from both ends at once, until the two meet.
import type { GraphSpec, TracedGraph, TracedQueue, Tracer } from '#algoviz';

/** One of the two searches: its queue, what it has reached, and how it got there. */
class Side {
  readonly queue: TracedQueue<number>;
  readonly parent: number[];
  readonly dist: number[]; // -1: not reached by this search
  readonly finished: string; // the state its processed nodes are shown in
  processed = 0; // how many nodes it has taken out of its queue

  constructor(g: TracedGraph, t: Tracer, name: string, start: number, finished: string) {
    this.queue = t.queue(name, 'g');
    this.parent = new Array<number>(g.size()).fill(-1);
    this.dist = new Array<number>(g.size()).fill(-1);
    this.finished = finished;
    this.dist[start] = 0;
    g.setValue(start, 0);
    g.markNode(start, 'frontier');
    this.queue.push(start);
  }
}

/**
 * Process every node now in the queue: one whole layer.
 *
 * Returns the edge [u, v] on which this search first touches a node of the other one.
 */
function expandLayer(g: TracedGraph, side: Side, other: Side): [number, number] | null {
  const layer = side.queue.size();
  for (let k = 0; k < layer; k++) {
    const u = side.queue.pop();
    side.processed += 1;
    g.markNode(u, 'active');
    for (const v of g.neighbors(u)) {
      if (other.dist[v] !== -1) {
        return [u, v]; // v belongs to the other search: the two have met
      }
      if (side.dist[v] === -1) {
        side.dist[v] = side.dist[u] + 1;
        side.parent[v] = u;
        g.setValue(v, side.dist[v]);
        g.markEdge(u, v, 'tree');
        g.markNode(v, 'frontier');
        side.queue.push(v);
      }
    }
    g.markNode(u, side.finished);
  }
  return null;
}

/** The nodes from `node` back to where this search started. */
function walkBack(side: Side, node: number): number[] {
  const nodes = [node];
  while (side.parent[nodes[nodes.length - 1]] !== -1) {
    nodes.push(side.parent[nodes[nodes.length - 1]]);
  }
  return nodes;
}

/** Return the nodes of a shortest path from source to target, or [] if there is none. */
export function bidirectionalSearch(g: TracedGraph, t: Tracer, source: number, target: number): number[] {
  if (source === target) {
    g.markNode(source, 'path');
    return [source];
  }
  const forward = new Side(g, t, 'forward', source, 'visited');
  const backward = new Side(g, t, 'backward', target, 'done');

  let meeting: [number, number] | null = null;
  let turn = forward;
  let waiting = backward;
  while (meeting === null && !turn.queue.empty() && !waiting.queue.empty()) {
    meeting = expandLayer(g, turn, waiting);
    t.set('nodes processed', forward.processed + backward.processed);
    [turn, waiting] = [waiting, turn];
  }
  if (meeting === null) {
    t.note('One search has nothing left to explore, so no path joins the two ends');
    return [];
  }

  // The meeting edge has one end in each search: a was reached from the source, b from the target.
  const [a, b] = forward.dist[meeting[0]] !== -1 ? meeting : [meeting[1], meeting[0]];
  const path = [...walkBack(forward, a).reverse(), ...walkBack(backward, b)];
  t.note(
    `The searches meet on edge ${g.label(a)} – ${g.label(b)}: ` +
      `${forward.dist[a]} + 1 + ${backward.dist[b]} = ${path.length - 1} edges`,
  );
  path.forEach((node, k) => {
    g.markNode(node, 'path');
    if (k + 1 < path.length) {
      g.markEdge(node, path[k + 1], 'path');
    }
  });
  return path;
}

/** How many nodes ordinary breadth-first search from the source takes out of its queue
 * before it reaches the target, or before it gives up. Runs untraced, for comparison. */
function nodesProcessedByPlainSearch(g: TracedGraph, source: number, target: number): number {
  const adjacent: number[][] = Array.from({ length: g.size() }, () => []);
  for (const { u, v } of g.edges()) {
    adjacent[u].push(v);
    adjacent[v].push(u);
  }
  const seen = new Array<boolean>(g.size()).fill(false);
  seen[source] = true;
  const queue = [source];
  let processed = 0;
  while (processed < queue.length && !seen[target]) {
    const u = queue[processed];
    processed += 1;
    for (const v of adjacent[u]) {
      if (!seen[v]) {
        seen[v] = true;
        queue.push(v);
      }
    }
  }
  return processed;
}

export function run(input: { graph: GraphSpec; source: number; target: number }, t: Tracer): void {
  const g = t.graph('g', input.graph);
  const source = input.source;
  const target = input.target;
  bidirectionalSearch(g, t, source, target);
  const plain = nodesProcessedByPlainSearch(g, source, target);
  t.note(`Breadth-first search from ${g.label(source)} alone would have processed ${plain} nodes to learn the same`);
}
