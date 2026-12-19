// Dynamic array: an array that grows by moving into a larger block when its block is full.
import type { TracedArray, Tracer } from '#algoviz';

/** Values in one contiguous block of memory, with spare slots at the end for values still to come. */
export class DynamicArray {
  private readonly t: Tracer;
  private readonly blocks: TracedArray[];
  private current = 0;
  size = 0;
  private capacity: number;
  private readonly factor: number;
  private readonly add: number;
  private readonly shrinkAt: number;
  private copies = 0;

  constructor(t: Tracer, capacity: number, factor: number, add: number, shrinkAt: number, largest: number) {
    this.t = t;
    // Two regions of memory. The values live in one of them; a move copies them to the other.
    this.blocks = [t.array('block A', new Array<number>(largest).fill(0)), t.array('block B', new Array<number>(largest).fill(0))];
    this.capacity = capacity;
    this.factor = factor; // multiply the capacity by this when full; 0 to add a fixed number of slots instead
    this.add = add;
    this.shrinkAt = shrinkAt; // halve the block when only one slot in this many is used; 0 for never
    this.blocks[0].extent(0, capacity);
    this.blocks[1].extent(0, 0);
  }

  /** Add a value at the end. Usually one write; now and then a move first. */
  append(value: number): void {
    if (this.size === this.capacity) {
      this.t.note(`The block is full: ${this.size} of ${this.capacity} slots`);
      this.move(this.factor > 0 ? this.capacity * this.factor : this.capacity + this.add);
    }
    this.blocks[this.current].set(this.size, value);
    this.size += 1;
    this.t.set('size', this.size);
  }

  /** Remove and return the last value. */
  pop(): number {
    const block = this.blocks[this.current];
    this.size -= 1;
    const value = block.get(this.size);
    block.extent(this.size, this.capacity);
    this.t.set('size', this.size);
    if (this.shrinkAt > 0 && this.capacity > 1 && this.size * this.shrinkAt <= this.capacity) {
      this.t.note(`Only ${this.size} of ${this.capacity} slots are used: move to a smaller block`);
      this.move(Math.floor(this.capacity / 2));
    }
    return value;
  }

  /** The value at position `i`: one read, wherever `i` is. */
  get(i: number): number {
    return this.blocks[this.current].get(i);
  }

  /** Allocate a block with the new capacity, copy every value across, and free the old block. */
  private move(capacity: number): void {
    const old = this.blocks[this.current];
    const fresh = this.blocks[1 - this.current];
    fresh.extent(0, capacity);
    for (let i = 0; i < this.size; i++) {
      fresh.set(i, old.get(i));
    }
    this.copies += this.size;
    old.extent(0, 0);
    this.current = 1 - this.current;
    this.capacity = capacity;
    this.t.set('capacity', capacity);
    this.t.set('copies', this.copies);
  }

  /** The values in order, untraced. */
  toArray(): number[] {
    const values: number[] = [];
    for (let i = 0; i < this.size; i++) {
      values.push(this.blocks[this.current].peek(i));
    }
    return values;
  }
}

type Operation = [string, ...number[]];

/** The largest block the operations will need, found by counting without storing anything. */
function largestCapacity(operations: Operation[], capacity: number, factor: number, add: number, shrinkAt: number): number {
  let size = 0;
  let largest = capacity;
  for (const operation of operations) {
    if (operation[0] === 'append') {
      if (size === capacity) {
        capacity = factor > 0 ? capacity * factor : capacity + add;
        largest = Math.max(largest, capacity);
      }
      size += 1;
    } else if (operation[0] === 'pop' && size > 0) {
      size -= 1;
      if (shrinkAt > 0 && capacity > 1 && size * shrinkAt <= capacity) {
        capacity = Math.floor(capacity / 2);
      }
    }
  }
  return largest;
}

interface Input {
  capacity: number;
  factor: number;
  add: number;
  shrink_at: number;
  operations: Operation[];
}

export function run(input: Input, t: Tracer): void {
  const { capacity, factor, add } = input;
  const shrinkAt = input.shrink_at;
  const largest = largestCapacity(input.operations, capacity, factor, add, shrinkAt);
  const items = new DynamicArray(t, capacity, factor, add, shrinkAt, largest);
  t.set('size', 0);
  t.set('capacity', capacity);
  t.set('copies', 0);
  for (const operation of input.operations) {
    if (operation[0] === 'append') {
      items.append(operation[1]);
    } else if (operation[0] === 'pop') {
      if (items.size > 0) {
        items.pop();
      }
    } else {
      if (operation[1] < items.size) {
        items.get(operation[1]);
      }
    }
  }
}
