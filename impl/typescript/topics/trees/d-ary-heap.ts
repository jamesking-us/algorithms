// A d-ary min-heap: a complete tree in an array in which every node has up to d children.
import type { TracedArray, TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * A min-heap of integers with a fixed capacity. The children of items[i] are items[d*i+1] to items[d*i+d].
 *
 * The array is the heap. The tree below it draws the same values in the same places, so
 * that the shape is visible: node i of the tree always shows items[i].
 */
export class DAryHeap {
  private readonly t: Tracer;
  private readonly d: number;
  private readonly capacity: number;
  private size: number;
  private readonly items: TracedArray;
  private readonly tree: TracedNodes;
  private readonly shown: TracedNode[] = []; // the tree node that shows each slot

  /** Start with the given values, in any order, and arrange them as a heap. */
  constructor(t: Tracer, d: number, capacity: number, values: readonly number[] = []) {
    this.t = t;
    this.d = d;
    this.capacity = capacity;
    this.size = values.length;
    this.items = t.array('items', [...values, ...new Array<number>(capacity - this.size).fill(0)]);
    this.tree = t.nodes('tree', 'tree');
    this.items.extent(this.size, capacity);
    this.items.range('heap', 0, this.size - 1);
    for (let i = 0; i < this.size; i++) {
      this.grow(i);
    }
    this.showSize();
    if (this.size > 1) {
      this.heapify();
    }
  }

  parent(i: number): number {
    return Math.floor((i - 1) / this.d);
  }

  firstChild(i: number): number {
    return this.d * i + 1;
  }

  /** Floyd's construction: sift down every parent, from the last one back to the root. */
  heapify(): void {
    this.t.note('Heapify: sift down every parent, from the last one back to the root');
    for (let i = this.parent(this.size - 1); i >= 0; i--) {
      this.siftDown(i);
    }
  }

  /** Add a value in the next free slot and let it rise. Refused when the heap is full. */
  insert(value: number): boolean {
    if (this.size === this.capacity) {
      this.t.note('The heap is full: insert refused');
      return false;
    }
    this.items.set(this.size, value);
    this.grow(this.size);
    this.size += 1;
    this.items.range('heap', 0, this.size - 1);
    this.showSize();
    this.siftUp(this.size - 1);
    return true;
  }

  /** Remove and return the smallest value, or null if the heap is empty. */
  extractMin(): number | null {
    if (this.size === 0) {
      this.t.note('The heap is empty: extract_min refused');
      return null;
    }
    const smallest = this.items.get(0);
    this.t.set('extracted', smallest);
    const last = this.size - 1;
    if (last > 0) {
      this.exchange(0, last); // the last leaf takes the root's place
    }
    this.size -= 1;
    this.items.extent(this.size, this.capacity);
    this.items.range('heap', 0, this.size - 1);
    this.shrink(last);
    this.showSize();
    this.siftDown(0);
    return smallest;
  }

  /** Let items[i] rise while it is smaller than its parent. */
  siftUp(i: number): void {
    while (i > 0) {
      const parent = this.parent(i);
      if (!this.items.less(i, parent)) {
        break;
      }
      this.exchange(i, parent);
      i = parent;
    }
  }

  /** Let items[i] sink until none of its children is smaller. Finding the smallest child takes d - 1 comparisons. */
  siftDown(i: number): void {
    while (this.firstChild(i) < this.size) {
      const first = this.firstChild(i);
      const last = Math.min(first + this.d, this.size) - 1;
      this.items.range('children', first, last);
      let best = first;
      for (let child = first + 1; child <= last; child++) {
        if (this.items.less(child, best)) {
          best = child;
        }
      }
      if (!this.items.less(best, i)) {
        break;
      }
      this.exchange(i, best);
      i = best;
    }
    this.items.range('children', 1, 0);
  }

  /** Swap two slots of the array, and the two values the tree shows for them. */
  exchange(i: number, j: number): void {
    this.items.swap(i, j);
    this.shown[i].value = this.items.peek(i);
    this.shown[j].value = this.items.peek(j);
  }

  /** Draw slot i in the tree, as the last child of its parent. */
  grow(i: number): void {
    const node = this.tree.create(this.items.peek(i));
    node.note(`[${i}]`);
    this.shown.push(node);
    if (i > 0) {
      const above = this.shown[this.parent(i)];
      above.setChildren([...above.children(), node]);
    }
  }

  /** Take slot i, the last one, out of the tree. */
  shrink(i: number): void {
    const node = this.shown.pop()!;
    if (i > 0) {
      const above = this.shown[this.parent(i)];
      above.setChildren(above.children().slice(0, -1));
    }
    this.tree.free(node);
  }

  /** The size, and the number of levels the tree needs for it. */
  showSize(): void {
    this.t.set('size', this.size);
    let levels = 0;
    let full = 0; // how many slots the first `levels` levels hold
    let width = 1;
    while (full < this.size) {
      full += width;
      width *= this.d;
      levels += 1;
    }
    this.t.set('levels', levels);
  }

  /** The values in array order, untraced. */
  toArray(): number[] {
    return this.items.toArray().slice(0, this.size);
  }
}

type Operation = [string, ...number[]];

export function run(input: { d: number; capacity: number; values: number[]; operations: Operation[] }, t: Tracer): void {
  t.set('d', input.d);
  const heap = new DAryHeap(t, input.d, input.capacity, input.values);
  for (const operation of input.operations) {
    if (operation[0] === 'insert') {
      heap.insert(operation[1]);
    } else if (operation[0] === 'extract_min') {
      heap.extractMin();
    }
  }
}
