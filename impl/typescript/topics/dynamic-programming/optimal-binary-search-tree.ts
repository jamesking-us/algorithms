// Optimal binary search tree: the search tree that makes the fewest comparisons when some keys are wanted more often.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * The best search tree for keys in increasing order, where key k is searched for frequencies[k] times.
 *
 * The cost of a tree is the number of comparisons all those searches make together: a key at depth d,
 * counting the root as depth 1, costs d comparisons each time it is looked up.
 */
class OptimalSearchTree {
  keys: number[];
  frequencies: number[];
  t: Tracer;
  cost: TracedGrid;
  roots: TracedGrid;
  root: number[][];
  tree: TracedNodes;

  constructor(keys: number[], frequencies: number[], t: Tracer) {
    const n = keys.length;
    this.keys = keys;
    this.frequencies = frequencies;
    this.t = t;
    const labels = keys.map((key) => String(key));
    this.cost = t.table('cost', labels, labels); // cost[i][j]: the best tree for keys i..j
    this.roots = t.table('root', labels, labels); // the key at the root of that tree
    this.root = keys.map(() => new Array<number>(n).fill(0)); // the same root, as a position among the keys
    this.tree = t.nodes('tree', 'tree');
  }

  /** Fill both tables, shortest ranges first, and return the cost of the best tree for all the keys. */
  fill(): number {
    const n = this.keys.length;
    if (n === 0) {
      return 0;
    }
    const before = new Array<number>(n + 1).fill(0); // before[k]: the frequencies of the first k keys added up
    for (let k = 0; k < n; k++) {
      before[k + 1] = before[k] + this.frequencies[k];
      this.cost.set(k, k, this.frequencies[k]); // one key: it is the root, one comparison per search
      this.roots.set(k, k, this.keys[k]);
      this.root[k][k] = k;
    }

    for (let length = 2; length <= n; length++) {
      this.t.set('range length', length);
      for (let i = 0; i < n - length + 1; i++) {
        const j = i + length - 1;
        let best = -1;
        for (let r = i; r <= j; r++) { // try each key of the range as the root
          const left = r > i ? this.cost.get(i, r - 1) : 0;
          const right = r < j ? this.cost.get(r + 1, j) : 0;
          if (best === -1 || left + right < best) { // on a tie the smaller key stays
            best = left + right;
            this.root[i][j] = r;
          }
        }
        // Under a root, every key of the range is one level deeper: one more comparison per search.
        this.cost.set(i, j, best + before[j + 1] - before[i]);
        this.roots.set(i, j, this.keys[this.root[i][j]]);
      }
    }
    this.t.set('comparisons', this.cost.value(0, n - 1));
    return this.cost.value(0, n - 1);
  }

  /** Hang the best tree for keys i..j under `parent`: its root first, then the two sides of the root. */
  grow(i: number, j: number, parent: TracedNode | null = null): void {
    if (i > j) {
      return;
    }
    const r = this.root[i][j];
    this.roots.mark(i, j, 'path');
    const node = this.tree.create(this.keys[r]);
    node.note('×' + String(this.frequencies[r]));
    if (parent === null) {
      this.tree.pointer('root', node);
    } else if (this.keys[r] < parent.peek()) {
      parent.left = node;
    } else {
      parent.right = node;
    }
    this.grow(i, r - 1, node);
    this.grow(r + 1, j, node);
  }
}

export function run(input: { keys: number[]; frequencies: number[] }, t: Tracer): void {
  const best = new OptimalSearchTree(input.keys, input.frequencies, t);
  best.fill();
  best.grow(0, input.keys.length - 1);
}
