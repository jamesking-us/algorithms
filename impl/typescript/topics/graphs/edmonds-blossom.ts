// Edmonds' blossom algorithm: a largest matching in any graph, shrinking odd cycles so that augmenting paths can be found.
import type { GraphSpec, TracedGraph, TracedQueue, Tracer } from '#algoviz';

/**
 * An undirected graph and a matching in it, grown one augmenting path at a time.
 *
 * A search from a free root builds a tree of alternating paths. Even nodes are an even number of
 * steps from the root (the root itself, and nodes reached along a matched edge); odd nodes are
 * reached along an unmatched edge. An edge between two even nodes closes an odd cycle, a blossom:
 * every node on it can be reached with an even number of steps one way round or the other, so the
 * whole cycle is treated as one even node, its base. `base[v]` is the base of the outermost blossom
 * holding v, and `parent` remembers how to walk round it when the path is finally flipped.
 */
class Blossom {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  readonly match: number[]; // each node's partner, or -1 if it is free
  private readonly parent: number[]; // an odd node's predecessor on the alternating path back to the root
  private readonly base: number[];
  private readonly even: boolean[];
  private readonly inBlossom: boolean[];
  private root = -1;
  private readonly queue: TracedQueue<number>;
  private readonly nodeShown: string[];
  private readonly edgeShown: string[][];

  constructor(g: TracedGraph, t: Tracer) {
    this.g = g;
    this.t = t;
    const n = g.size();
    this.match = new Array<number>(n).fill(-1);
    this.parent = new Array<number>(n).fill(-1);
    this.base = Array.from({ length: n }, (_, v) => v);
    this.even = new Array<boolean>(n).fill(false);
    this.inBlossom = new Array<boolean>(n).fill(false);
    this.queue = t.queue('queue', 'g');
    this.nodeShown = new Array<string>(n).fill('idle');
    this.edgeShown = Array.from({ length: n }, () => new Array<string>(n).fill('idle'));
  }

  // -- what the picture shows ----------------------------------------------------------------

  /** Mark node v by its role in the search, if that changed. */
  paint(v: number): void {
    let state: string;
    if (v === this.root) {
      state = 'pivot';
    } else if (this.inBlossom[v]) {
      state = 'target';
    } else if (this.even[v]) {
      state = 'frontier';
    } else if (this.parent[v] !== -1) {
      state = 'visited';
    } else if (this.match[v] !== -1) {
      state = 'path';
    } else {
      state = 'idle';
    }
    if (this.nodeShown[v] !== state) {
      this.nodeShown[v] = state;
      this.g.markNode(v, state);
    }
  }

  paintEdge(u: number, v: number, state: string): void {
    if (this.edgeShown[u][v] !== state) {
      this.edgeShown[u][v] = state;
      this.edgeShown[v][u] = state;
      this.g.markEdge(u, v, state);
    }
  }

  names(nodes: number[]): string {
    return nodes.map((v) => this.g.label(v)).join(' ');
  }

  // -- the search ----------------------------------------------------------------------------

  /** The base where the tree paths from two even nodes back to the root first meet. */
  commonBase(a: number, b: number): number {
    const seen = new Array<boolean>(this.g.size()).fill(false);
    for (;;) {
      a = this.base[a];
      seen[a] = true;
      if (this.match[a] === -1) {
        break; // a is the root
      }
      a = this.parent[this.match[a]];
    }
    for (;;) {
      b = this.base[b];
      if (seen[b]) {
        return b;
      }
      b = this.parent[this.match[b]];
    }
  }

  /**
   * Walk from even node v up to the base `top`, flagging the blossoms passed.
   *
   * Each odd node on the way gets `child` as its new parent, so that later a path can leave it
   * in the other direction round the cycle.
   */
  markCycle(v: number, top: number, child: number, cycle: boolean[]): void {
    while (this.base[v] !== top) {
      cycle[this.base[v]] = true;
      cycle[this.base[this.match[v]]] = true;
      this.parent[v] = child;
      child = this.match[v];
      v = this.parent[this.match[v]];
    }
  }

  /** Edge v-w joins two even nodes: shrink the odd cycle it closes into one blossom. */
  shrink(v: number, w: number): void {
    const n = this.g.size();
    const top = this.commonBase(v, w);
    const cycle = new Array<boolean>(n).fill(false);
    this.markCycle(v, top, w, cycle);
    this.markCycle(w, top, v, cycle);
    this.paintEdge(v, w, 'target');
    for (let i = 0; i < n; i++) {
      if (cycle[this.base[i]]) {
        this.base[i] = top;
        if (!this.even[i]) {
          this.even[i] = true; // an odd node of the blossom can now be left by an unmatched edge
          this.queue.push(i);
        }
      }
    }
    const members: number[] = [];
    for (let i = 0; i < n; i++) {
      if (this.base[i] === top) {
        members.push(i);
      }
    }
    for (const i of members) {
      this.inBlossom[i] = true;
      this.paint(i);
    }
    this.t.note(`Odd cycle: blossom ${this.names(members)} shrinks into its base ${this.g.label(top)}, an even node`);
  }

  /** Search from a free root. Returns the free node an augmenting path reaches, or -1. */
  findPath(root: number): number {
    this.root = root;
    this.even[root] = true;
    this.paint(root);
    this.queue.push(root);
    while (!this.queue.empty()) {
      const v = this.queue.pop();
      this.g.markNode(v, 'active');
      this.nodeShown[v] = 'active';
      for (const w of this.g.neighbors(v)) {
        if (this.base[v] === this.base[w] || this.match[v] === w) {
          continue; // inside one blossom, or the matched edge already in the tree
        }
        if (w === root || (this.match[w] !== -1 && this.parent[this.match[w]] !== -1)) {
          this.shrink(v, w); // w is even too
        } else if (this.parent[w] === -1) {
          this.parent[w] = v;
          this.paintEdge(v, w, 'tree');
          this.paint(w);
          if (this.match[w] === -1) {
            while (!this.queue.empty()) {
              this.queue.pop();
            }
            return w;
          }
          const partner = this.match[w];
          this.even[partner] = true;
          this.paint(partner);
          this.queue.push(partner);
        }
      }
      this.paint(v);
    }
    return -1;
  }

  /** Flip every edge on the path from the root to the free node `end`. */
  augment(end: number): void {
    const path: number[] = [];
    let v = end;
    while (v !== -1) {
      path.push(v);
      path.push(this.parent[v]);
      v = this.match[this.parent[v]];
    }
    this.t.note(`Augmenting path ${this.names(path)}: every edge on it changes sides`);
    v = end;
    while (v !== -1) {
      const previous = this.parent[v];
      const after = this.match[previous];
      if (after !== -1) {
        this.paintEdge(previous, after, 'idle');
      }
      this.match[v] = previous;
      this.match[previous] = v;
      this.paintEdge(v, previous, 'path');
      v = after;
    }
  }

  /** Forget the search: only the matching stays on screen. */
  reset(): void {
    const n = this.g.size();
    this.root = -1;
    for (let v = 0; v < n; v++) {
      this.parent[v] = -1;
      this.base[v] = v;
      this.even[v] = false;
      this.inBlossom[v] = false;
    }
    for (let v = 0; v < n; v++) {
      this.paint(v);
    }
    for (const { u, v } of this.g.edges()) {
      this.paintEdge(u, v, this.match[u] === v ? 'path' : 'idle');
    }
  }

  /** Start from the given matched pairs and search from every free node. Returns the number of pairs. */
  grow(start: number[][]): number {
    for (const [u, v] of start) {
      this.match[u] = v;
      this.match[v] = u;
      this.paintEdge(u, v, 'path');
    }
    for (let v = 0; v < this.g.size(); v++) {
      this.paint(v);
    }
    let pairs = start.length;
    this.t.set('pairs', pairs);
    for (let root = 0; root < this.g.size(); root++) {
      if (this.match[root] === -1) {
        const end = this.findPath(root);
        if (end !== -1) {
          this.augment(end);
          pairs += 1;
          this.t.set('pairs', pairs);
        } else {
          this.t.note(`No augmenting path starts at ${this.g.label(root)}: it stays free`);
        }
        this.reset();
      }
    }
    return pairs;
  }
}

/** Return each node's partner in a largest matching (-1 if it has none), starting from the pairs given. */
export function maximumMatching(g: TracedGraph, t: Tracer, start: number[][]): number[] {
  const blossom = new Blossom(g, t);
  blossom.grow(start);
  return blossom.match;
}

export function run(input: { graph: GraphSpec; matching: number[][] }, t: Tracer): void {
  t.legend('pivot', 'Root');
  t.legend('frontier', 'Even');
  t.legend('visited', 'Odd');
  t.legend('target', 'Blossom');
  t.legend('path', 'Matched');
  maximumMatching(t.graph('g', input.graph), t, input.matching);
}
