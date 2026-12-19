// IDA*: depth-first searches that give up beyond a bound on cost so far plus estimated cost to go, raising the bound each time.
import type { GraphSpec, GridSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** Depth-first searches from one source, each cut off where cost so far plus estimate exceeds a bound. */
class BoundedSearch {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly estimate: TracedGrid; // one row: the estimated cost from each node to the goal
  private readonly goal: number;
  private readonly onPath: boolean[];
  private touched: number[] = []; // the nodes shown in this round
  readonly path: number[] = []; // filled in backwards once the goal is found
  nextBound: number | null = null; // the smallest f that went over the bound in this round
  expanded = 0;
  cost = 0; // what the route found costs

  constructor(g: TracedGraph, t: Tracer, estimate: TracedGrid, goal: number) {
    this.g = g;
    this.t = t;
    this.estimate = estimate;
    this.goal = goal;
    this.onPath = new Array<boolean>(g.size()).fill(false);
  }

  /** Depth-first search from u, reached at this cost, that never revisits its own path. Returns whether it reached the goal. */
  search(u: number, cost: number, bound: number): boolean {
    const h = this.estimate.get(0, u);
    const f = cost + h;
    this.g.setValue(u, f);
    if (!this.touched.includes(u)) {
      this.touched.push(u);
    }
    if (f > bound) {
      this.g.markNode(u, 'rejected'); // over the bound: this round goes no further here
      if (this.nextBound === null || f < this.nextBound) {
        this.nextBound = f;
        this.t.set('next bound', f);
      }
      return false;
    }
    if (u === this.goal) {
      this.path.push(u);
      this.cost = cost;
      return true;
    }

    this.g.markNode(u, 'active');
    this.onPath[u] = true;
    this.expanded += 1;
    for (const v of this.g.neighbors(u)) {
      if (!this.onPath[v]) {
        this.g.markEdge(u, v, 'tree');
        if (this.search(v, cost + Math.trunc(this.g.weight(u, v)), bound)) {
          this.path.push(u);
          return true;
        }
        this.g.markEdge(u, v, 'idle');
      }
    }
    this.onPath[u] = false;
    this.g.markNode(u, 'visited');
    return false;
  }

  /** Wipe this round's numbers and marks before the next round starts again from the source. */
  clear(): void {
    for (const u of this.touched) {
      this.g.setValue(u, null);
      this.g.markNode(u, u === this.goal ? 'target' : 'idle');
    }
    this.touched = [];
  }
}

/** Return the nodes of a cheapest path from source to goal ([] if there is none),
 * the number of rounds, and the number of node expansions over all rounds. */
export function idaStar(
  g: TracedGraph,
  t: Tracer,
  estimate: TracedGrid,
  source: number,
  goal: number,
): [number[], number, number] {
  const search = new BoundedSearch(g, t, estimate, goal);
  g.markNode(goal, 'target');
  let bound = estimate.get(0, source);
  let rounds = 0;
  while (true) {
    rounds += 1;
    t.set('round', rounds);
    t.set('bound', bound);
    search.nextBound = null;
    t.set('next bound', null);
    const found = search.search(source, 0, bound);
    t.set('expanded', search.expanded);
    if (found) {
      const path = [...search.path].reverse();
      path.forEach((u, k) => {
        g.markNode(u, 'path');
        if (k > 0) {
          g.markEdge(path[k - 1], u, 'path');
        }
      });
      t.set('route cost', search.cost);
      return [path, rounds, search.expanded];
    }
    if (search.nextBound === null) {
      t.note('Nothing went over the bound, so every route has been tried: there is no route to the goal');
      return [[], rounds, search.expanded];
    }
    search.clear();
    bound = search.nextBound;
  }
}

export function run(input: { graph: GraphSpec; estimate: GridSpec; source: number; goal: number }, t: Tracer): void {
  const g = t.graph('g', input.graph);
  const estimate = t.grid('estimate', input.estimate);
  idaStar(g, t, estimate, input.source, input.goal);
}
