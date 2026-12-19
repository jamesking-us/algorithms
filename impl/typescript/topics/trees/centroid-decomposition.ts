// Centroid decomposition: remove a node that splits the tree into pieces of at most half its size, and repeat in every piece.
import type { GraphSpec, TracedGraph, TracedNode, TracedNodes, Tracer } from '#algoviz';

const NONE = -1;

/**
 * Builds the centroid tree of a tree.
 *
 * A centroid of a tree of `total` nodes is a node whose removal leaves no piece of more than
 * total / 2 nodes; every tree has one. Removing it and recursing into each piece gives the
 * centroid tree: its root is the first centroid and the children of a centroid are the
 * centroids of the pieces it left. Every piece is at most half the size of the one before,
 * so the centroid tree is at most log2(n) + 1 levels deep.
 */
export class CentroidDecomposition {
  private readonly t: Tracer;
  private readonly tree: TracedGraph;
  private readonly n: number;
  private readonly removed: boolean[];
  private readonly size: number[];
  private readonly centroids: TracedNodes;
  private readonly order: number[] = []; // the centroids in the order they are found

  constructor(t: Tracer, tree: TracedGraph) {
    this.t = t;
    this.tree = tree;
    this.n = tree.size();
    this.removed = new Array<boolean>(this.n).fill(false);
    this.size = new Array<number>(this.n).fill(0);
    this.centroids = t.nodes('centroid tree', 'tree');
    t.legend('done', 'Removed centroid');
    t.legend('rejected', 'Cut');
  }

  /** The centroid tree of the piece that contains `entry`. */
  decompose(entry: number): TracedNode {
    return this.decomposeFrom(entry, null, '');
  }

  private decomposeFrom(entry: number, above: TracedNode | null, field: string): TracedNode {
    const total = this.sizes(entry, NONE);
    if (total > 1) {
      this.t.note(`A piece of ${total} nodes: from ${this.tree.label(entry)}, step towards any part of more than ${Math.floor(total / 2)}`);
    }
    const centroid = this.find(entry, total);
    this.removed[centroid] = true;
    this.order.push(centroid);
    this.tree.markNode(centroid, 'done');
    const node = this.centroids.create(centroid, this.tree.label(centroid));
    if (above !== null) {
      above.setChild(field, node);
    }
    const pieces: number[] = [];
    for (const v of this.tree.neighbors(centroid)) {
      if (!this.removed[v]) {
        pieces.push(v);
      }
    }
    for (const v of pieces) {
      this.tree.markEdge(centroid, v, 'rejected'); // removing the centroid cuts its edges
    }
    if (pieces.length > 0) {
      this.t.note(`Remove ${this.tree.label(centroid)}: ${pieces.length} piece${pieces.length > 1 ? 's' : ''} left, `
        + `none bigger than ${Math.floor(total / 2)}`);
    }
    pieces.forEach((v, k) => {
      this.decomposeFrom(v, node, String(k));
    });
    return node;
  }

  /** The size of u's subtree within its piece, with the piece hung from the node the search began at. */
  private sizes(u: number, parent: number): number {
    this.size[u] = 1;
    for (const v of this.tree.neighbors(u)) {
      if (v !== parent && !this.removed[v]) {
        this.size[u] += this.sizes(v, u);
      }
    }
    this.tree.setValue(u, this.size[u]);
    return this.size[u];
  }

  /** Walk from the entry towards a part of more than total / 2 nodes until there is none. */
  private find(entry: number, total: number): number {
    let u = entry;
    let cameFrom = NONE;
    const walked = [u];
    this.tree.markNode(u, 'active');
    while (true) {
      let heavier = NONE;
      for (const v of this.tree.neighbors(u)) {
        if (heavier === NONE && v !== cameFrom && !this.removed[v] && 2 * this.size[v] > total) {
          heavier = v;
        }
      }
      if (heavier === NONE) {
        break; // every part below u is at most half, and so is the part above: total - size[u] < total / 2
      }
      cameFrom = u;
      u = heavier;
      walked.push(u);
      this.tree.markNode(u, 'active');
    }
    for (const v of walked.slice(0, -1)) {
      this.tree.markNode(v, 'idle');
    }
    return u;
  }
}

export function run(input: { tree: GraphSpec; start: number }, t: Tracer): void {
  const tree = t.graph('tree', input.tree);
  const decomposition = new CentroidDecomposition(t, tree);
  decomposition.decompose(input.start);
}
