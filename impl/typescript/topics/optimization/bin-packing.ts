// Bin packing: put items into as few bins of a fixed capacity as possible. Four quick rules (next fit, first
// fit, best fit, first fit decreasing) against the lower bound and the true optimum, found by exhaustive search
// on these small inputs.
import type { TracedArray, TracedPlane, Tracer } from '#algoviz';

const RULES = ['next fit', 'first fit', 'best fit', 'first fit decreasing'];

/** The open bin the item goes into under the rule, or -1 to open a new bin. `space` is the room left in each. */
function chooseBin(rule: string, space: number[], size: number): number {
  if (rule === 'next fit') {
    const last = space.length - 1;
    return last >= 0 && space[last] >= size ? last : -1; // only the newest bin is still open
  }
  let choice = -1;
  for (let b = 0; b < space.length; b++) {
    if (space[b] >= size) {
      if (rule !== 'best fit') {
        return b; // first fit: the first bin with room
      }
      if (choice === -1 || space[b] < space[choice]) {
        choice = b; // best fit: the bin with the least room that is still enough
      }
    }
  }
  return choice;
}

/** The positions of the items, largest first, ties in input order (insertion sort). */
function largestFirst(sizes: number[]): number[] {
  const order = [...sizes.keys()];
  for (let i = 1; i < order.length; i++) {
    let k = i;
    while (k > 0 && sizes[order[k - 1]] < sizes[order[k]]) {
      [order[k - 1], order[k]] = [order[k], order[k - 1]];
      k -= 1;
    }
  }
  return order;
}

/** The sizes in the order the rule takes them: first fit decreasing sorts them first. */
function inOrder(rule: string, sizes: number[]): number[] {
  if (rule === 'first fit decreasing') {
    return largestFirst(sizes).map((i) => sizes[i]);
  }
  return [...sizes];
}

/** Place the items in order, by the rule. Returns the number of bins. `view`, if given, draws each step. */
function pack(rule: string, sizes: number[], capacity: number, view: View | null): number {
  const space: number[] = [];
  for (let i = 0; i < sizes.length; i++) {
    if (view !== null) {
      view.items!.pointer('item', i);
    }
    const size = view === null ? sizes[i] : view.items!.get(i);
    let b = chooseBin(rule, space, size);
    if (b === -1) {
      space.push(capacity);
      b = space.length - 1;
      if (view !== null) {
        view.openBin(b);
      }
    }
    if (view !== null) {
      view.place(i, b, capacity - space[b], size);
    }
    space[b] -= size;
  }
  if (view !== null) {
    view.items!.pointer('item', -1);
  }
  return space.length;
}

/** The optimum, by trying every bin for every item, largest first, and cutting off branches that cannot win. */
function fewestBins(sizes: number[], capacity: number): number {
  const order = [...sizes].sort((a, b) => b - a);
  let best = order.length;
  const space: number[] = [];

  const place = (i: number): void => {
    if (space.length >= best) {
      return;
    }
    if (i === order.length) {
      best = space.length;
      return;
    }
    for (let b = 0; b < space.length; b++) {
      if (space[b] >= order[i]) {
        space[b] -= order[i];
        place(i + 1);
        space[b] += order[i];
      }
    }
    space.push(capacity - order[i]);
    place(i + 1);
    space.pop();
  };

  place(0);
  return best;
}

/** The bins drawn on a plane: an outline per bin and a shaded box per item, with its label. */
class View {
  plane: TracedPlane;
  capacity: number;
  labels: string[];
  items: TracedArray | null = null;
  opened = 0;
  placed: string[] = [];
  points: number[] = [];

  constructor(plane: TracedPlane, capacity: number, labels: string[]) {
    this.plane = plane;
    this.capacity = capacity;
    this.labels = labels;
  }

  openBin(b: number): void {
    const c = this.capacity;
    this.plane.path(`bin ${b + 1}`, [[b + 0.05, 0.0], [b + 0.95, 0.0], [b + 0.95, c], [b + 0.05, c]], true);
    this.opened += 1;
  }

  place(i: number, b: number, level: number, size: number): void {
    const name = this.labels[i];
    const box: [number, number][] = [[b + 0.15, level + 0.1], [b + 0.85, level + 0.1], [b + 0.85, level + size - 0.1], [b + 0.15, level + size - 0.1]];
    this.plane.path(name, box, true, 'visited', true);
    this.points.push(this.plane.add(b + 0.5, level + size / 2, `${name} ${size}`));
    this.placed.push(name);
  }

  /** Empty every bin before the next rule runs. */
  clear(): void {
    this.plane.removeAll(this.points);
    for (const name of this.placed) {
      this.plane.path(name, []);
    }
    for (let b = 0; b < this.opened; b++) {
      this.plane.path(`bin ${b + 1}`, []);
    }
    this.points = [];
    this.placed = [];
    this.opened = 0;
  }
}

/** Pack the items by each rule in turn and return the number of bins each one used. */
export function binPacking(sizes: number[], capacity: number, t: Tracer): number[] {
  const n = sizes.length;
  const labels = sizes.map((_, i) => String.fromCharCode(97 + i));
  const widest = Math.max(...RULES.map((rule) => pack(rule, inOrder(rule, sizes), capacity, null)));
  const plane = t.plane('bins', {
    x_min: 0, x_max: widest, y_min: 0, y_max: capacity, x_label: 'bin',
    y_label: 'space used',
  });
  const table = t.table('bins used', [...RULES, 'lower bound', 'optimum'], ['bins']);
  const total = sizes.reduce((sum, size) => sum + size, 0);
  const lower = Math.floor((total + capacity - 1) / capacity);
  table.set(4, 0, lower);
  t.note(`Total size ${total}, capacity ${capacity}: no packing can use fewer than ${lower} bins`);
  const view = new View(plane, capacity, labels);
  view.items = t.labelledArray('items', sizes, labels);
  const used: number[] = [];
  for (const rule of RULES) {
    if (rule === 'first fit decreasing') {
      const order = largestFirst(sizes);
      view.labels = order.map((i) => labels[i]);
      view.items = t.labelledArray('items, largest first', order.map((i) => sizes[i]), view.labels);
      t.note('First fit decreasing: sort the items, largest first, then use first fit');
    }
    if (rule !== RULES[0]) {
      view.clear();
    }
    t.set('rule', rule);
    const peeked: number[] = [];
    for (let i = 0; i < n; i++) {
      peeked.push(view.items.peek(i));
    }
    const count = pack(rule, peeked, capacity, view);
    table.set(used.length, 0, count);
    used.push(count);
  }
  const best = fewestBins(sizes, capacity);
  table.set(5, 0, best);
  for (let row = 0; row < 4; row++) {
    table.mark(row, 0, used[row] === best ? 'done' : 'rejected');
  }
  t.note(`Trying every placement finds ${best} bins. Next fit used ${used[0]}, first fit ${used[1]}, best fit ${used[2]}, `
    + `first fit decreasing ${used[3]}`);
  return used;
}

interface Input {
  items: number[];
  capacity: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Optimal');
  t.legend('rejected', 'More than optimal');
  binPacking(input.items, input.capacity, t);
}
