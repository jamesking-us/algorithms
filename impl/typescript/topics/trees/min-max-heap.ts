// A min-max heap: a binary heap whose levels alternate between min and max, so that both the smallest and the largest value are at hand.
import type { TracedArray, Tracer } from '#algoviz';

/** Whether items[i] is on a min level: the root's level, then every second level below it. */
function isMinLevel(i: number): boolean {
  let level = 0;
  while (i > 0) {
    i = Math.floor((i - 1) / 2);
    level += 1;
  }
  return level % 2 === 0;
}

/**
 * A min-max heap of integers with a fixed capacity, stored as a binary heap is.
 *
 * Every value on a min level (depth 0, 2, 4...) is the smallest in its subtree; every value
 * on a max level (depth 1, 3, 5...) is the largest in its subtree. So the smallest value is
 * the root and the largest is one of the root's two children.
 */
export class MinMaxHeap {
  private readonly t: Tracer;
  private readonly capacity: number;
  private size = 0;
  private readonly items: TracedArray;

  constructor(t: Tracer, capacity: number) {
    this.t = t;
    this.capacity = capacity;
    this.items = t.array('items', new Array<number>(capacity).fill(0), 'heap');
    this.items.range('heap', 0, -1);
    this.t.set('size', 0);
  }

  /** Add a value in the next free slot and let it rise among the min or the max levels. Refused when full. */
  insert(value: number): boolean {
    if (this.size === this.capacity) {
      this.t.note('The heap is full: insert refused');
      return false;
    }
    const i = this.size;
    this.items.set(i, value);
    this.size += 1;
    this.items.range('heap', 0, this.size - 1);
    this.t.set('size', this.size);
    this.pushUp(i);
    return true;
  }

  /** Compare the new value with its parent once to learn which kind of level it belongs to, then climb by grandparents. */
  private pushUp(i: number): void {
    if (i === 0) {
      return;
    }
    const parent = Math.floor((i - 1) / 2);
    if (isMinLevel(i)) {
      if (this.items.less(parent, i)) {
        this.t.note('Larger than its parent, a max node: swap, then climb the max levels by grandparents');
        this.items.swap(i, parent);
        this.pushUpMax(parent);
      } else {
        this.t.note('Not larger than its parent, a max node: climb the min levels by grandparents');
        this.pushUpMin(i);
      }
    } else {
      if (this.items.less(i, parent)) {
        this.t.note('Smaller than its parent, a min node: swap, then climb the min levels by grandparents');
        this.items.swap(i, parent);
        this.pushUpMin(parent);
      } else {
        this.t.note('Not smaller than its parent, a min node: climb the max levels by grandparents');
        this.pushUpMax(i);
      }
    }
  }

  /** Rise two levels at a time while smaller than the grandparent. */
  private pushUpMin(i: number): void {
    while (i > 2) {
      const grandparent = Math.floor((Math.floor((i - 1) / 2) - 1) / 2);
      if (!this.items.less(i, grandparent)) {
        break;
      }
      this.items.swap(i, grandparent);
      i = grandparent;
    }
  }

  /** Rise two levels at a time while larger than the grandparent. */
  private pushUpMax(i: number): void {
    while (i > 2) {
      const grandparent = Math.floor((Math.floor((i - 1) / 2) - 1) / 2);
      if (!this.items.less(grandparent, i)) {
        break;
      }
      this.items.swap(i, grandparent);
      i = grandparent;
    }
  }

  /** Remove and return the smallest value, the root; null if the heap is empty. */
  deleteMin(): number | null {
    if (this.size === 0) {
      this.t.note('The heap is empty: delete_min refused');
      return null;
    }
    this.t.note('The smallest value is the root');
    return this.removeAt(0, 'min');
  }

  /** Remove and return the largest value, the larger child of the root; null if the heap is empty. */
  deleteMax(): number | null {
    if (this.size === 0) {
      this.t.note('The heap is empty: delete_max refused');
      return null;
    }
    let at = 0;
    if (this.size === 2) {
      at = 1;
    } else if (this.size > 2) {
      at = this.items.less(1, 2) ? 2 : 1;
    }
    this.t.note(at > 0 ? 'The largest value is the larger child of the root' : 'One value: it is the largest too');
    return this.removeAt(at, 'max');
  }

  /** Take items[at] out: the last leaf takes its place and sinks. */
  private removeAt(at: number, which: string): number {
    this.items.mark(at, 'target');
    const removed = this.items.get(at);
    this.t.set(which, removed);
    const last = this.size - 1;
    if (at !== last) {
      this.items.swap(at, last); // the last leaf takes the removed value's place
    }
    this.size -= 1;
    this.items.range('heap', 0, this.size - 1);
    this.items.set(last, 0);
    this.items.mark(at, 'idle');
    this.t.set('size', this.size);
    if (at < this.size) {
      this.pushDown(at);
    }
    return removed;
  }

  private pushDown(i: number): void {
    if (isMinLevel(i)) {
      this.pushDownMin(i);
    } else {
      this.pushDownMax(i);
    }
  }

  /** Sink on the min levels: swap with the smallest child or grandchild while it is smaller. */
  private pushDownMin(i: number): void {
    while (2 * i + 1 < this.size) {
      const m = this.extremeBelow(i, true);
      if (m > 2 * i + 2) { // a grandchild
        if (!this.items.less(m, i)) {
          break;
        }
        this.items.swap(m, i);
        const parent = Math.floor((m - 1) / 2);
        if (this.items.less(parent, m)) { // it may now be larger than the max level between them
          this.items.swap(m, parent);
        }
        i = m;
      } else { // a child, on a max level: the value has no grandchildren to pass
        if (this.items.less(m, i)) {
          this.items.swap(m, i);
        }
        break;
      }
    }
  }

  /** Sink on the max levels: swap with the largest child or grandchild while it is larger. */
  private pushDownMax(i: number): void {
    while (2 * i + 1 < this.size) {
      const m = this.extremeBelow(i, false);
      if (m > 2 * i + 2) { // a grandchild
        if (!this.items.less(i, m)) {
          break;
        }
        this.items.swap(m, i);
        const parent = Math.floor((m - 1) / 2);
        if (this.items.less(m, parent)) { // it may now be smaller than the min level between them
          this.items.swap(m, parent);
        }
        i = m;
      } else { // a child, on a min level
        if (this.items.less(i, m)) {
          this.items.swap(m, i);
        }
        break;
      }
    }
  }

  /** The index of the smallest (or largest) of the children and grandchildren of items[i]. */
  private extremeBelow(i: number, smallest: boolean): number {
    const firstChild = 2 * i + 1;
    const candidates = [firstChild, firstChild + 1, 2 * firstChild + 1, 2 * firstChild + 2,
      2 * firstChild + 3, 2 * firstChild + 4];
    let best = firstChild;
    for (const c of candidates.slice(1)) {
      if (c >= this.size) {
        break;
      }
      if (smallest ? this.items.less(c, best) : this.items.less(best, c)) {
        best = c;
      }
    }
    return best;
  }

  /** The values in array order, untraced. */
  toArray(): number[] {
    return this.items.toArray().slice(0, this.size);
  }
}

type Operation = [string, ...number[]];

function apply(heap: MinMaxHeap, operation: Operation): void {
  const name = operation[0];
  if (name === 'insert') {
    heap.insert(operation[1]);
  } else if (name === 'delete_min') {
    heap.deleteMin();
  } else if (name === 'delete_max') {
    heap.deleteMax();
  }
}

export function run(input: { capacity: number; operations: Operation[] }, t: Tracer): void {
  const heap = new MinMaxHeap(t, input.capacity);
  for (const operation of input.operations) {
    apply(heap, operation);
  }
}
