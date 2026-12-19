// Branch and bound for the 0/1 knapsack: search the tree of take-or-skip choices, pruning every branch whose bound cannot beat the best packing found.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

/** Item numbers, the most valuable per unit of weight first. Equal ratios keep their input order. */
function byValuePerWeight(weights: number[], values: number[]): number[] {
  const order = [...weights.keys()];
  for (let i = 1; i < order.length; i++) {
    let k = i;
    // values[a] / weights[a] > values[b] / weights[b], compared without division
    while (k > 0 && values[order[k]] * weights[order[k - 1]] > values[order[k - 1]] * weights[order[k]]) {
      [order[k], order[k - 1]] = [order[k - 1], order[k]];
      k -= 1;
    }
  }
  return order;
}

/** Items already sorted by value per unit of weight, and the search over them. */
class Knapsack {
  items: TracedGrid;
  nodes: TracedNodes;
  t: Tracer;
  labels: string[];
  weights: number[];
  values: number[];
  capacity: number;
  best = 0; // the incumbent: the most valuable packing found so far (the empty one to begin with)
  taken: boolean[] = []; // the choices on the way down to the node being explored
  bestTaken: boolean[] = [];

  constructor(items: TracedGrid, nodes: TracedNodes, t: Tracer, labels: string[],
    weights: number[], values: number[], capacity: number) {
    this.items = items;
    this.nodes = nodes;
    this.t = t;
    this.labels = labels;
    this.weights = weights;
    this.values = values;
    this.capacity = capacity;
  }

  /**
   * The fractional relaxation: fill the room left greedily and take a fraction of the first item that does not fit.
   *
   * No packing below this node can be worth more. Values are whole numbers, so the bound is rounded down.
   */
  bound(level: number, weight: number, value: number): number {
    let room = this.capacity - weight;
    let total = value;
    let k = level;
    while (k < this.weights.length && this.weights[k] <= room) {
      room -= this.weights[k];
      total += this.values[k];
      k += 1;
    }
    if (k < this.weights.length) {
      total += Math.floor(this.values[k] * room / this.weights[k]);
    }
    return total;
  }

  /** Explore the node that has decided the first `level` items, holding this weight and value. */
  search(node: TracedNode, level: number, weight: number, value: number): void {
    node.mark('active');
    if (value > this.best) {
      // Every node is a packing that fits: the items taken so far.
      this.best = value;
      this.bestTaken = [...this.taken];
      this.t.set('best', this.best);
    }
    if (level === this.weights.length) {
      node.mark('visited');
      return;
    }
    const bound = this.bound(level, weight, value);
    node.note('≤' + String(bound));
    if (bound === value) {
      // No item below fits in the room left, so this node's packing is the best its branch holds.
      this.t.note('Nothing more fits below this node: its packing is complete');
      node.mark('visited');
      return;
    }
    if (bound <= this.best) {
      this.t.note(`Bound ${bound} cannot beat the best packing, ${this.best}: prune`);
      node.mark('rejected');
      return;
    }

    this.items.mark(level, 0, 'active');
    const label = this.labels[level];
    if (weight + this.weights[level] <= this.capacity) {
      const take = this.nodes.create(value + this.values[level], `+${label} ${value + this.values[level]}`);
      node.left = take;
      this.taken.push(true);
      this.search(take, level + 1, weight + this.weights[level], value + this.values[level]);
      this.taken.pop();
    } else {
      // Taking the item would break the weight limit: that branch does not exist.
      const heavy = this.nodes.create(value, `+${label} over`);
      node.left = heavy;
      heavy.mark('rejected');
    }
    const skip = this.nodes.create(value, `-${label} ${value}`);
    node.right = skip;
    this.taken.push(false);
    this.search(skip, level + 1, weight, value);
    this.taken.pop();
    this.items.mark(level, 0, 'idle');
    node.mark('visited');
  }
}

interface Input {
  items: { label: string; weight: number; value: number }[];
  capacity: number;
}

export function run(input: Input, t: Tracer): void {
  const given = input.items;
  const capacity = input.capacity;
  const order = byValuePerWeight(given.map((item) => item.weight), given.map((item) => item.value));
  const labels = order.map((k) => given[k].label);
  const weights = order.map((k) => given[k].weight);
  const values = order.map((k) => given[k].value);
  const items = t.table('items', labels, ['weight', 'value', 'value per weight']);
  for (let r = 0; r < order.length; r++) {
    items.set(r, 0, weights[r]);
    items.set(r, 1, values[r]);
    items.setReal(r, 2, values[r] / weights[r]);
  }
  t.set('capacity', capacity);
  t.legend('rejected', 'Pruned');
  t.legend('path', 'Best packing');
  const nodes = t.nodes('search tree', 'tree');
  const knapsack = new Knapsack(items, nodes, t, labels, weights, values, capacity);
  t.set('best', 0);
  const root = nodes.create(0, 'start 0');
  knapsack.search(root, 0, 0, 0);

  // The answer: the path from the root down to the node that set the final incumbent.
  let node = root;
  node.mark('path');
  for (const taken of knapsack.bestTaken) {
    node = (taken ? node.left : node.right)!;
    node.mark('path');
  }
  t.note(`Best packing: value ${knapsack.best}`);
}
