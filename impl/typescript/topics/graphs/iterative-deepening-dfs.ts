// Iterative deepening depth-first search: depth-limited searches with limits 0, 1, 2, ... until one finds the target.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** Depth-limited searches from one source. Each remembers only the path it is on. */
class Deepening {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly target: number;
  private readonly beyond: number[][]; // untraced adjacency, to tell whether there is anything past a node
  private readonly onPath: boolean[];
  private readonly visits: number[]; // how often each node has been visited, over all rounds
  total = 0;
  private touched: number[] = []; // the nodes marked in this round
  readonly path: number[] = []; // filled in backwards once the target is found
  cutOff = false;

  constructor(g: TracedGraph, t: Tracer, target: number) {
    this.g = g;
    this.t = t;
    this.target = target;
    this.beyond = Array.from({ length: g.size() }, () => []);
    for (const { u, v } of g.edges()) {
      this.beyond[u].push(v);
      if (!g.directed) {
        this.beyond[v].push(u);
      }
    }
    this.onPath = new Array<boolean>(g.size()).fill(false);
    this.visits = new Array<number>(g.size()).fill(0);
  }

  /**
   * Depth-first search from u that goes at most `budget` more edges and never revisits its own path.
   *
   * Returns whether it reached the target. Sets cutOff if it stopped at a node with more beyond it.
   */
  search(u: number, budget: number): boolean {
    this.t.enter('search', { node: this.g.label(u), budget });
    this.visits[u] += 1;
    this.total += 1;
    this.g.setValue(u, this.visits[u]);
    if (u === this.target) {
      this.path.push(u);
      this.t.exit();
      return true;
    }
    this.touched.push(u);
    if (budget === 0) {
      if (this.beyond[u].some((v) => !this.onPath[v])) {
        this.cutOff = true; // the limit stopped us here: a deeper round may find more
        this.g.markNode(u, 'frontier');
      } else {
        this.g.markNode(u, 'visited');
      }
      this.t.exit();
      return false;
    }

    this.g.markNode(u, 'active');
    this.onPath[u] = true;
    for (const v of this.g.neighbors(u)) {
      if (!this.onPath[v]) {
        this.g.markEdge(u, v, 'tree');
        if (this.search(v, budget - 1)) {
          this.path.push(u);
          this.t.exit();
          return true;
        }
        this.g.markEdge(u, v, 'idle');
      }
    }
    this.onPath[u] = false;
    this.g.markNode(u, 'visited');
    this.t.exit();
    return false;
  }

  /** Forget this round's marks before the next round starts again from the source. */
  clear(): void {
    for (const u of this.touched) {
      this.g.markNode(u, 'idle');
    }
    this.touched = [];
  }
}

/** Return a fewest-edges path from source to target ([] if there is none) and the number of nodes visited. */
export function iterativeDeepening(g: TracedGraph, t: Tracer, source: number, target: number): [number[], number] {
  const search = new Deepening(g, t, target);
  g.markNode(target, 'target');
  let limit = 0;
  while (true) {
    t.set('limit', limit);
    const before = search.total;
    search.cutOff = false;
    const found = search.search(source, limit);
    t.set('visited this round', search.total - before);
    t.set('visited in all', search.total);
    if (found) {
      const path = [...search.path].reverse();
      path.forEach((u, k) => {
        g.markNode(u, 'path');
        if (k > 0) {
          g.markEdge(path[k - 1], u, 'path');
        }
      });
      return [path, search.total];
    }
    if (!search.cutOff) {
      t.note('Nothing was cut off by the limit, so every reachable node has been seen: there is no route');
      return [[], search.total];
    }
    search.clear();
    limit += 1;
  }
}

export function run(input: { graph: GraphSpec; source: number; target: number }, t: Tracer): void {
  iterativeDeepening(t.graph('g', input.graph), t, input.source, input.target);
}
