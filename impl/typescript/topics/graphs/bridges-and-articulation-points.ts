// Bridges and articulation points: one depth-first search finds every edge and node the graph cannot lose.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const DISC = 0; // the two rows of the table
const LOW = 1;

/** A depth-first search that numbers nodes as it discovers them and tracks how high each subtree can climb. */
class Search {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly times: TracedGrid;
  readonly disc: number[]; // when each node was discovered, counting from 1; 0: not yet
  private readonly low: number[]; // the earliest node its subtree reaches with at most one edge that leaves the tree
  private clock = 0;
  readonly bridges: [number, number][] = [];
  readonly isCut: boolean[];

  constructor(g: TracedGraph, t: Tracer) {
    this.g = g;
    this.t = t;
    this.times = t.table(
      'times',
      ['disc', 'low'],
      Array.from({ length: g.size() }, (_, u) => g.label(u)),
    );
    this.disc = new Array<number>(g.size()).fill(0);
    this.low = new Array<number>(g.size()).fill(0);
    this.isCut = new Array<boolean>(g.size()).fill(false);
  }

  private setLow(u: number, time: number): void {
    this.low[u] = time;
    this.times.set(LOW, u, time);
    this.g.setValue(u, time);
  }

  /** Explore everything reachable from u that is not discovered yet. `parent` is -1 at a root. */
  visit(u: number, parent: number): void {
    const g = this.g;
    const t = this.t;
    t.enter('visit', { node: g.label(u) });
    this.clock += 1;
    this.disc[u] = this.clock;
    this.times.set(DISC, u, this.clock);
    this.setLow(u, this.clock);
    g.markNode(u, 'active');
    let children = 0;
    for (const v of g.neighbors(u)) {
      if (v === parent) {
        continue; // the edge we came down
      }
      if (this.disc[v] === 0) {
        children += 1;
        if (parent === -1 && children === 2) {
          this.foundRootCut(u);
        }
        g.markEdge(u, v, 'tree');
        this.visit(v, u);
        if (this.low[v] < this.low[u]) {
          this.setLow(u, this.low[v]); // whatever v's subtree reaches, u's subtree reaches too
        }
        if (this.low[v] > this.disc[u]) {
          this.foundBridge(u, v);
        }
        if (parent !== -1 && this.low[v] >= this.disc[u] && !this.isCut[u]) {
          this.foundCut(u, v);
        }
      } else if (this.disc[v] < this.disc[u]) {
        g.markEdge(u, v, 'rejected'); // an edge back up to an ancestor: it closes a cycle
        if (this.disc[v] < this.low[u]) {
          this.setLow(u, this.disc[v]);
        }
      }
    }
    if (!this.isCut[u]) {
      g.markNode(u, 'visited');
    }
    t.exit();
  }

  private foundBridge(u: number, v: number): void {
    const g = this.g;
    this.t.note(
      `low[${g.label(v)}] = ${this.low[v]} > disc[${g.label(u)}] = ${this.disc[u]}: nothing under ` +
        `${g.label(v)} reaches ${g.label(u)} or higher, so ${g.label(u)} – ${g.label(v)} is a bridge`,
    );
    this.bridges.push([u, v]);
    g.markEdge(u, v, 'target');
    this.t.set('bridges', this.bridges.length);
  }

  private foundCut(u: number, v: number): void {
    const g = this.g;
    this.t.note(
      `low[${g.label(v)}] = ${this.low[v]} ≥ disc[${g.label(u)}] = ${this.disc[u]}: everything under ` +
        `${g.label(v)} hangs on ${g.label(u)}, so ${g.label(u)} is a cut vertex`,
    );
    this.markCut(u);
  }

  private foundRootCut(u: number): void {
    const g = this.g;
    this.t.note(
      `${g.label(u)} is where the search began and it has a second subtree: ` +
        `only ${g.label(u)} joins the two, so it is a cut vertex`,
    );
    this.markCut(u);
  }

  private markCut(u: number): void {
    this.isCut[u] = true;
    this.g.markNode(u, 'target');
    this.t.set('cut vertices', this.isCut.filter((cut) => cut).length);
  }
}

/** Return the bridges, as [parent, child] pairs in the order they are proved, and the cut vertices. */
export function bridgesAndArticulationPoints(g: TracedGraph, t: Tracer): [[number, number][], number[]] {
  const search = new Search(g, t);
  t.set('bridges', 0);
  t.set('cut vertices', 0);
  for (let start = 0; start < g.size(); start++) {
    if (search.disc[start] === 0) {
      search.visit(start, -1);
    }
  }
  const cuts: number[] = [];
  for (let u = 0; u < g.size(); u++) {
    if (search.isCut[u]) {
      cuts.push(u);
    }
  }
  return [search.bridges, cuts];
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  bridgesAndArticulationPoints(t.graph('g', input.graph), t);
}
