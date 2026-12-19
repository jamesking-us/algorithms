// Yen's algorithm: the k cheapest loopless paths from a source to a target, each new one a detour from one found before.
import type { GraphSpec, TracedGraph, TracedPriorityQueue, Tracer } from '#algoviz';

const INFINITY = Infinity;

/**
 * Dijkstra's algorithm on what is left of the graph: the cheapest path from source to target, or [] if none.
 *
 * The next node to settle is the unsettled one with the smallest distance, the lower number on a tie.
 */
function cheapestPath(g: TracedGraph, source: number, target: number, removedNode: boolean[], removedEdge: boolean[][]): number[] {
  const n = g.size();
  const dist = new Array<number>(n).fill(INFINITY);
  const parent = new Array<number>(n).fill(-1);
  const done = new Array<boolean>(n).fill(false);
  dist[source] = 0;
  for (;;) {
    let u = -1;
    for (let v = 0; v < n; v++) {
      if (!done[v] && !removedNode[v] && dist[v] < INFINITY && (u === -1 || dist[v] < dist[u])) {
        u = v;
      }
    }
    if (u === -1 || u === target) {
      break;
    }
    done[u] = true;
    for (const v of g.neighbors(u)) {
      if (removedNode[v] || removedEdge[u][v]) {
        continue;
      }
      const candidate = dist[u] + g.weight(u, v);
      if (candidate < dist[v]) {
        dist[v] = candidate;
        parent[v] = u;
      }
    }
  }
  if (dist[target] === INFINITY) {
    return [];
  }
  const path = [target];
  while (path[path.length - 1] !== source) {
    path.push(parent[path[path.length - 1]]);
  }
  path.reverse();
  return path;
}

function pathCost(g: TracedGraph, path: number[]): number {
  let total = 0;
  for (let i = 0; i < path.length - 1; i++) {
    total += g.weight(path[i], path[i + 1]);
  }
  return Math.trunc(total);
}

/** The path as its node labels, e.g. "C-E-F-H (cost 5)". */
function describe(g: TracedGraph, path: number[]): string {
  return path.map((v) => g.label(v)).join('-') + ` (cost ${pathCost(g, path)})`;
}

function samePath(a: number[], b: number[]): boolean {
  return a.length === b.length && a.every((v, i) => v === b[i]);
}

class Yen {
  readonly g: TracedGraph;
  readonly t: Tracer;
  readonly found: number[][] = []; // the paths found so far, cheapest first
  readonly candidates: number[][] = []; // every candidate ever offered, in order: its number is its place here
  readonly queue: TracedPriorityQueue<number>;
  readonly inFound: boolean[][]; // edges on a path found so far

  constructor(g: TracedGraph, t: Tracer) {
    this.g = g;
    this.t = t;
    this.queue = t.priorityQueue('candidates');
    this.inFound = Array.from({ length: g.size() }, () => new Array<boolean>(g.size()).fill(false));
  }

  accept(path: number[]): void {
    this.found.push(path);
    for (let i = 0; i < path.length - 1; i++) {
      this.inFound[path[i]][path[i + 1]] = true;
      if (!this.g.directed) {
        this.inFound[path[i + 1]][path[i]] = true;
      }
      this.g.markEdge(path[i], path[i + 1], 'path');
    }
    this.t.set(`path ${this.found.length}`, describe(this.g, path));
  }

  /** Put an edge back as it was: part of a path found, or plain. */
  restore(u: number, v: number): void {
    this.g.markEdge(u, v, this.inFound[u][v] ? 'path' : 'idle');
  }

  /** Leave the previous path at its node i, and find the cheapest way to the target that is not a path found already. */
  spur(previous: number[], i: number, target: number): void {
    const g = this.g;
    const n = g.size();
    const root = previous.slice(0, i + 1);
    const spurNode = previous[i];
    const removedNode = new Array<boolean>(n).fill(false);
    const removedEdge = Array.from({ length: n }, () => new Array<boolean>(n).fill(false));
    // The root path may not be crossed again, and no found path that shares the root may be followed onwards.
    for (const v of root.slice(0, -1)) {
      removedNode[v] = true;
    }
    for (const path of this.found) {
      if (path.length > i + 1 && samePath(path.slice(0, i + 1), root)) {
        removedEdge[path[i]][path[i + 1]] = true;
      }
    }

    g.markNode(spurNode, 'pivot');
    for (let k = 0; k < i; k++) {
      g.markNode(root[k], 'rejected');
      g.markEdge(root[k], root[k + 1], 'tree');
    }
    const removed: [number, number][] = [];
    for (let u = 0; u < n; u++) {
      for (let v = 0; v < n; v++) {
        if (removedEdge[u][v]) {
          removed.push([u, v]);
        }
      }
    }
    for (const [u, v] of removed) {
      g.markEdge(u, v, 'rejected');
    }

    const detour = cheapestPath(g, spurNode, target, removedNode, removedEdge);
    if (detour.length > 0) {
      for (let k = 0; k < detour.length - 1; k++) {
        g.markEdge(detour[k], detour[k + 1], 'frontier');
      }
      const whole = [...root.slice(0, -1), ...detour];
      if (this.candidates.some((c) => samePath(c, whole))) {
        this.t.note(`Spur from ${g.label(spurNode)} gives ${describe(g, whole)} again: it is already a candidate`);
      } else {
        this.candidates.push(whole);
        this.queue.push(this.candidates.length, pathCost(g, whole));
        this.t.note(`Spur from ${g.label(spurNode)}: candidate ${this.candidates.length} is ${describe(g, whole)}`);
      }
      for (let k = 0; k < detour.length - 1; k++) {
        this.restore(detour[k], detour[k + 1]);
      }
    } else {
      this.t.note(`Spur from ${g.label(spurNode)}: with those edges removed the target cannot be reached`);
    }

    for (const [u, v] of removed) {
      this.restore(u, v);
    }
    for (let k = 0; k < i; k++) {
      g.markNode(root[k], 'idle');
      this.restore(root[k], root[k + 1]);
    }
    g.markNode(spurNode, 'idle');
  }
}

/** Return up to k loopless paths from source to target, cheapest first. */
export function yen(g: TracedGraph, t: Tracer, source: number, target: number, k: number): number[][] {
  const search = new Yen(g, t);
  g.markNode(target, 'target');
  const nothingRemoved = new Array<boolean>(g.size()).fill(false);
  const noEdgeRemoved = Array.from({ length: g.size() }, () => new Array<boolean>(g.size()).fill(false));
  const first = cheapestPath(g, source, target, nothingRemoved, noEdgeRemoved);
  if (first.length === 0) {
    t.note('The target cannot be reached at all');
    return [];
  }
  search.accept(first);
  while (search.found.length < k) {
    const previous = search.found[search.found.length - 1];
    for (let i = 0; i < previous.length - 1; i++) {
      search.spur(previous, i, target);
    }
    if (search.queue.empty()) {
      t.note(`No candidates are left: there are only ${search.found.length} loopless paths`);
      break;
    }
    const best = search.queue.pop();
    search.accept(search.candidates[best - 1]);
  }
  return search.found;
}

export function run(input: { graph: GraphSpec; source: number; target: number; k: number }, t: Tracer): void {
  t.legend('pivot', 'Spur node');
  t.legend('tree', 'Root path');
  t.legend('rejected', 'Removed');
  t.legend('frontier', 'Detour');
  t.legend('path', 'Path found');
  const g = t.graph('g', input.graph);
  yen(g, t, input.source, input.target, input.k);
}
