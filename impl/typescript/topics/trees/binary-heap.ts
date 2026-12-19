// A binary min-heap: a complete binary tree in an array, with the smallest value at the root.
import type { TracedArray, Tracer } from '#algoviz';

/** A min-heap of integers with a fixed capacity. The children of items[i] are items[2i+1] and items[2i+2]. */
export class BinaryHeap {
  private readonly t: Tracer;
  private readonly capacity: number;
  private size: number;
  private readonly items: TracedArray;

  /** Start with the given values, in any order, and arrange them as a heap. */
  constructor(t: Tracer, capacity: number, values: readonly number[] = []) {
    this.t = t;
    this.capacity = capacity;
    this.size = values.length;
    this.items = t.array('items', [...values, ...new Array<number>(capacity - this.size).fill(0)], 'heap');
    this.items.range('heap', 0, this.size - 1);
    this.t.set('size', this.size);
    if (this.size > 1) {
      this.heapify();
    }
  }

  /** Floyd's construction: sift down every parent, from the last one back to the root. */
  private heapify(): void {
    this.t.note('Heapify: sift down every parent, from the last one back to the root');
    for (let i = Math.floor(this.size / 2) - 1; i >= 0; i--) {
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
    this.size += 1;
    this.items.range('heap', 0, this.size - 1);
    this.t.set('size', this.size);
    this.siftUp(this.size - 1);
    return true;
  }

  /** The smallest value, which stays in the heap, or null if the heap is empty. */
  peek(): number | null {
    if (this.size === 0) {
      this.t.note('The heap is empty: nothing to peek at');
      return null;
    }
    return this.items.get(0);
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
      this.items.swap(0, last); // the last leaf takes the root's place
    }
    this.size -= 1;
    this.items.range('heap', 0, this.size - 1);
    this.items.set(last, 0);
    this.t.set('size', this.size);
    this.siftDown(0);
    return smallest;
  }

  /** Let items[i] rise while it is smaller than its parent, items[(i-1)/2]. */
  private siftUp(i: number): void {
    while (i > 0) {
      const parent = Math.floor((i - 1) / 2);
      if (!this.items.less(i, parent)) {
        break;
      }
      this.items.swap(i, parent);
      i = parent;
    }
  }

  /** Let items[i] sink until neither child is smaller. */
  private siftDown(i: number): void {
    while (2 * i + 1 < this.size) {
      let child = 2 * i + 1;
      if (child + 1 < this.size && this.items.less(child + 1, child)) {
        child += 1; // the smaller of the two children
      }
      if (!this.items.less(child, i)) {
        break;
      }
      this.items.swap(i, child);
      i = child;
    }
  }

  /** The values in array order, untraced. */
  toArray(): number[] {
    return this.items.toArray().slice(0, this.size);
  }
}

type Operation = [string, ...number[]];

function apply(heap: BinaryHeap, operation: Operation): void {
  const name = operation[0];
  if (name === 'insert') {
    heap.insert(operation[1]);
  } else if (name === 'extract_min') {
    heap.extractMin();
  } else if (name === 'peek') {
    heap.peek();
  }
}

interface Input {
  capacity: number;
  values: number[];
  operations: Operation[];
}

export function run(input: Input, t: Tracer): void {
  const heap = new BinaryHeap(t, input.capacity, input.values);
  for (const operation of input.operations) {
    apply(heap, operation);
  }
}
