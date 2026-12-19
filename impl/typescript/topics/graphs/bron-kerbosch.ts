// Bron-Kerbosch with pivoting: list every maximal clique of an undirected graph.
import type { GraphSpec, TracedGraph, TracedText, Tracer } from '#algoviz';

function sorted(nodes: number[]): number[] {
  return [...nodes].sort((a, b) => a - b);
}

/** The recursive search. Sets of nodes are lists in increasing node order. */
class CliqueFinder {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly found: TracedText;
  private readonly adjacent: boolean[][];
  private readonly shown: string[]; // the mark each node has on screen
  readonly cliques: number[][] = [];

  constructor(g: TracedGraph, t: Tracer, found: TracedText) {
    this.g = g;
    this.t = t;
    this.found = found;
    const n = g.size();
    this.adjacent = Array.from({ length: n }, () => new Array<boolean>(n).fill(false));
    for (const { u, v } of g.edges()) {
      this.adjacent[u][v] = true;
      this.adjacent[v][u] = true;
    }
    this.shown = new Array<string>(n).fill('idle');
  }

  /** Colour the nodes of R, P and X and the pivot, changing only the marks that differ. */
  show(r: number[], p: number[], x: number[], pivot: number): void {
    for (let v = 0; v < this.g.size(); v++) {
      let state: string;
      if (v === pivot) {
        state = 'pivot';
      } else if (r.includes(v)) {
        state = 'path';
      } else if (p.includes(v)) {
        state = 'frontier';
      } else if (x.includes(v)) {
        state = 'rejected';
      } else {
        state = 'idle';
      }
      if (this.shown[v] !== state) {
        this.shown[v] = state;
        this.g.markNode(v, state);
      }
    }
  }

  names(nodes: number[]): string {
    return '{' + nodes.map((v) => this.g.label(v)).join(', ') + '}';
  }

  /** The node of P or X with the most neighbours in P (the first in node order on a tie). */
  choosePivot(p: number[], x: number[]): number {
    let pivot = -1;
    let most = -1;
    for (const u of sorted([...p, ...x])) {
      let count = 0;
      for (const v of p) {
        if (this.adjacent[u][v]) {
          count += 1;
        }
      }
      if (count > most) {
        pivot = u;
        most = count;
      }
    }
    return pivot;
  }

  /**
   * Report every maximal clique that contains all of R, some of P and none of X.
   *
   * R is a clique; P holds the nodes that could extend it and X those that could too but whose
   * cliques have all been reported already.
   */
  expand(r: number[], p: number[], x: number[]): void {
    this.t.enter('expand', { R: this.names(r), P: this.names(p), X: this.names(x) });
    if (p.length === 0 && x.length === 0) {
      this.show(r, p, x, -1);
      this.cliques.push([...r]);
      for (const v of r) {
        this.g.markNode(v, 'done');
        this.shown[v] = 'done';
      }
      this.found.append('{' + r.map((v) => this.g.label(v)).join(',') + '} ');
    } else if (p.length === 0) {
      this.show(r, p, x, -1); // everything that could extend R is in X: these cliques were reported already
    } else {
      const pivot = this.choosePivot(p, x);
      this.show(r, p, x, pivot);
      // Every maximal clique contains the pivot or one of its non-neighbours, so branching on those is enough.
      for (const v of p.filter((w) => !this.adjacent[pivot][w])) {
        this.expand(
          sorted([...r, v]),
          p.filter((w) => this.adjacent[v][w]),
          x.filter((w) => this.adjacent[v][w]),
        );
        p = p.filter((w) => w !== v);
        x = sorted([...x, v]);
        this.show(r, p, x, pivot);
      }
    }
    this.t.exit();
  }
}

/** Return every maximal clique, each as a list of nodes in increasing order, in the order they are found. */
export function maximalCliques(g: TracedGraph, t: Tracer): number[][] {
  const finder = new CliqueFinder(g, t, t.text('cliques', ''));
  const all: number[] = [];
  for (let v = 0; v < g.size(); v++) {
    all.push(v);
  }
  finder.expand([], all, []);
  return finder.cliques;
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  t.legend('path', 'In R (the clique)');
  t.legend('frontier', 'In P (candidates)');
  t.legend('rejected', 'In X (excluded)');
  t.legend('done', 'Maximal clique');
  maximalCliques(t.graph('g', input.graph), t);
}
