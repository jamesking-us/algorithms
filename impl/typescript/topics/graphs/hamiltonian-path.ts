// Hamiltonian path by backtracking: extend a path to an unvisited neighbour, and step back from every dead end.
import type { GraphSpec, TracedGraph, TracedStack, Tracer } from '#algoviz';

/** The path built so far, kept on a stack, and which nodes it already visits. */
class Search {
  private readonly g: TracedGraph;
  private readonly cycle: boolean; // whether the path must also close up into a cycle
  private readonly stack: TracedStack<number>;
  readonly path: number[] = [];
  private readonly onPath: boolean[];

  constructor(g: TracedGraph, t: Tracer, cycle: boolean) {
    this.g = g;
    this.cycle = cycle;
    this.stack = t.stack('path', 'g');
    this.onPath = new Array<boolean>(g.size()).fill(false);
  }

  /** Add u to the path and try to finish it from there. If that fails, take u off again and return false. */
  extend(u: number): boolean {
    if (this.path.length > 0) {
      this.g.markEdge(this.path[this.path.length - 1], u, 'path');
    }
    this.path.push(u);
    this.onPath[u] = true;
    this.stack.push(u);
    this.g.markNode(u, this.path.length === 1 ? 'pivot' : 'path');

    if (this.path.length === this.g.size()) {
      if (!this.cycle) {
        return true;
      }
      for (const v of this.g.neighbors(u)) {
        if (v === this.path[0]) {
          this.g.markEdge(u, v, 'path'); // the edge back to the start closes the cycle
          return true;
        }
      }
    } else {
      for (const v of this.g.neighbors(u)) {
        if (!this.onPath[v] && this.extend(v)) {
          return true;
        }
      }
    }

    // A dead end: no way on from u reaches every node. Step back.
    this.stack.pop();
    this.onPath[u] = false;
    this.path.pop();
    this.g.markNode(u, 'idle');
    if (this.path.length > 0) {
      this.g.markEdge(this.path[this.path.length - 1], u, 'idle');
    }
    return false;
  }
}

/** Return the nodes of a path that visits every node once (closing into a cycle if `cycle`), or [] if there is none. */
export function hamiltonianPath(g: TracedGraph, t: Tracer, cycle: boolean): number[] {
  const search = new Search(g, t, cycle);
  // A cycle passes through every node, so it may as well start at the first; a path may start anywhere.
  const starts = cycle ? 1 : g.size();
  for (let start = 0; start < starts; start++) {
    if (search.extend(start)) {
      for (const u of search.path) {
        g.markNode(u, 'done');
      }
      t.set('length', search.path.length);
      return search.path;
    }
  }
  t.note(`Every start has been tried: there is no Hamiltonian ${cycle ? 'cycle' : 'path'}`);
  return [];
}

export function run(input: { graph: GraphSpec; cycle: boolean }, t: Tracer): void {
  hamiltonianPath(t.graph('g', input.graph), t, input.cycle);
}
