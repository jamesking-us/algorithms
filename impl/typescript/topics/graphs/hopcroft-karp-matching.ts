// Hopcroft-Karp: a largest matching in a bipartite graph, growing along many shortest augmenting paths per phase.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/**
 * A bipartite graph whose first `left` nodes are the left side, and a matching in it.
 *
 * Every edge joins a left node to a right node. The matching starts empty.
 */
class Matching {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly left: number;
  private readonly adj: number[][]; // the right nodes beside each left node
  readonly mate: number[]; // the node each node is matched with, or -1 if it is free
  private layer: number[]; // the node's layer in this phase, or -1 if it has none or is used up
  private size = 0;

  constructor(g: TracedGraph, t: Tracer, left: number) {
    this.g = g;
    this.t = t;
    this.left = left;
    this.adj = Array.from({ length: left }, () => []);
    for (const { u, v } of g.edges()) {
      this.adj[Math.min(u, v)].push(Math.max(u, v));
    }
    this.mate = new Array<number>(g.size()).fill(-1);
    this.layer = new Array<number>(g.size()).fill(-1);
  }

  /**
   * Breadth-first search from every free left node at once.
   *
   * It goes right along edges outside the matching and comes back left along edges in it,
   * one layer at a time, and stops at the first layer that holds a free right node.
   * Returns whether there is one: if so, the layers contain every shortest augmenting path.
   */
  private findLayers(): boolean {
    const n = this.g.size();
    const shown = this.layer.map((layer) => layer !== -1);
    this.layer = new Array<number>(n).fill(-1);
    let frontier: number[] = [];
    for (let u = 0; u < this.left; u++) {
      if (this.mate[u] === -1) {
        this.layer[u] = 0;
        this.g.setValue(u, 0);
        frontier.push(u);
      }
    }

    let found = false;
    let depth = 0;
    while (frontier.length > 0 && !found) {
      const reached: number[] = []; // the matched right nodes of the next layer
      for (const u of frontier) {
        for (const v of this.adj[u]) {
          if (this.layer[v] === -1) {
            this.g.inspect(u, v);
            this.layer[v] = depth + 1;
            this.g.setValue(v, depth + 1);
            if (this.mate[v] === -1) {
              found = true;
            } else {
              reached.push(v);
            }
          }
        }
      }
      frontier = [];
      if (!found) {
        for (const v of reached) {
          const u = this.mate[v]; // the only way on from a matched right node is back along its matched edge
          this.g.inspect(v, u);
          this.layer[u] = depth + 2;
          this.g.setValue(u, depth + 2);
          frontier.push(u);
        }
      }
      depth += 2;
    }

    for (let x = 0; x < n; x++) {
      if (shown[x] && this.layer[x] === -1) {
        this.g.setValue(x, null);
      }
    }
    return found;
  }

  /** Take x out of the layers: no other path of this phase may pass through it. */
  private use(x: number): void {
    this.layer[x] = -1;
    this.g.setValue(x, null);
  }

  /**
   * Depth-first search from left node u for a free right node, gaining one layer at every step.
   *
   * On the way back, every edge of the path changes sides: u takes the right node it
   * stepped to, and that node's old partner has already taken another.
   */
  private augment(u: number): boolean {
    this.t.enter('augment', { node: this.g.label(u) });
    for (const v of this.adj[u]) {
      if (this.layer[v] === this.layer[u] + 1) {
        this.g.markEdge(u, v, 'tree');
        const partner = this.mate[v];
        if (partner === -1) {
          this.g.markNode(v, 'done'); // a free right node: the path ends here
        }
        // A matched right node leads on only along its matched edge, and only to the next layer.
        if (partner === -1 || (this.layer[partner] === this.layer[v] + 1 && this.augment(partner))) {
          if (partner !== -1) {
            this.g.markEdge(partner, v, 'idle'); // no longer in the matching
          }
          this.mate[u] = v;
          this.mate[v] = u;
          this.g.markEdge(u, v, 'path');
          this.use(v);
          this.use(u);
          this.t.exit();
          return true;
        }
        this.g.markEdge(u, v, 'idle');
        this.use(v); // nothing beyond v: no later search needs to try it
      }
    }
    this.use(u);
    this.t.exit();
    return false;
  }

  /** Run phases until no augmenting path is left. Returns the number of phases. */
  grow(): number {
    let phases = 0;
    this.t.set('matched', 0);
    while (this.findLayers()) {
      phases += 1;
      this.t.set('phase', phases);
      for (let u = 0; u < this.left; u++) {
        if (this.mate[u] === -1 && this.augment(u)) {
          this.g.markNode(u, 'done');
          this.size += 1;
          this.t.set('matched', this.size);
        }
      }
    }
    return phases;
  }

  /**
   * Say why the matching cannot grow. Returns the left nodes the last search reached.
   *
   * If some left node is free, those nodes have fewer neighbours than there are of them.
   */
  explain(): number[] {
    const crowd: number[] = [];
    for (let u = 0; u < this.left; u++) {
      if (this.layer[u] !== -1) {
        crowd.push(u);
      }
    }
    if (crowd.length === 0) {
      if (2 * this.left === this.g.size()) {
        this.t.note('Every node is matched: the matching is perfect');
      } else {
        this.t.note('Every left node is matched, so no larger matching exists');
      }
      return crowd;
    }
    const beside: number[] = [];
    for (let v = this.left; v < this.g.size(); v++) {
      if (this.layer[v] !== -1) {
        beside.push(v);
      }
    }
    for (const u of crowd) {
      this.g.markNode(u, 'target');
    }
    this.t.note(
      `No free right node can be reached, so no larger matching exists. On the left, ${this.names(crowd)} ` +
        `can be matched only with ${this.names(beside)}: ${crowd.length} into ${beside.length} does not go`,
    );
    return crowd;
  }

  /** The labels of the nodes as a phrase: "a", "a and b", "a, b and c"; "nothing" if there are none. */
  private names(nodes: number[]): string {
    const labels = nodes.map((x) => this.g.label(x));
    if (labels.length === 0) {
      return 'nothing';
    }
    if (labels.length === 1) {
      return labels[0];
    }
    return labels.slice(0, -1).join(', ') + ' and ' + labels[labels.length - 1];
  }
}

/** Return each node's partner (-1 if it has none), the number of phases, and the left set that shows the matching is maximum. */
export function maximumMatching(g: TracedGraph, t: Tracer, left: number): [number[], number, number[]] {
  const matching = new Matching(g, t, left);
  const phases = matching.grow();
  const crowd = matching.explain();
  return [matching.mate, phases, crowd];
}

export function run(input: { graph: GraphSpec; left: number }, t: Tracer): void {
  maximumMatching(t.graph('g', input.graph), t, input.left);
}
