// A static array: a block of slots of fixed capacity, of which the first `size` hold values.
import type { TracedArray, Tracer } from '#algoviz';

export class StaticArray {
  private readonly t: Tracer;
  private readonly items: TracedArray;
  size: number;

  constructor(t: Tracer, capacity: number, values: number[]) {
    this.t = t;
    this.items = t.array('items', [...values, ...new Array<number>(capacity - values.length).fill(0)]);
    this.size = values.length;
    this.items.range('in use', 0, this.size - 1);
    this.t.set('size', this.size);
  }

  /** Return the value at an index, or null if no value is there. One step, wherever it is. */
  get(index: number): number | null {
    if (index < 0 || index >= this.size) {
      this.t.note(`Index ${index} is out of range: get refused`);
      return null;
    }
    return this.items.get(index);
  }

  /** Insert a value at an index. Every value from there on moves one slot right. */
  insert(index: number, value: number): boolean {
    if (this.size === this.items.size()) {
      this.t.note('The array is full: insert refused');
      return false;
    }
    if (index < 0 || index > this.size) {
      this.t.note(`Index ${index} is out of range: insert refused`);
      return false;
    }
    this.items.pointer('index', index);
    for (let i = this.size; i > index; i--) { // from the right, so nothing is overwritten
      const moved = this.items.get(i - 1);
      this.items.set(i, moved);
    }
    this.items.set(index, value);
    this.size += 1;
    this.items.range('in use', 0, this.size - 1);
    this.t.set('size', this.size);
    this.items.pointer('index', -1);
    return true;
  }

  /** Remove the value at an index and return it. Every value after it moves one slot left. */
  remove(index: number): number | null {
    if (index < 0 || index >= this.size) {
      this.t.note(`Index ${index} is out of range: remove refused`);
      return null;
    }
    this.items.pointer('index', index);
    const removed = this.items.get(index);
    for (let i = index; i < this.size - 1; i++) {
      const moved = this.items.get(i + 1);
      this.items.set(i, moved);
    }
    this.size -= 1; // the last slot keeps its old value, but it is no longer in use
    this.items.range('in use', 0, this.size - 1);
    this.t.set('size', this.size);
    this.items.pointer('index', -1);
    return removed;
  }

  /** The values in use, in order, untraced. */
  toArray(): number[] {
    return this.items.toArray().slice(0, this.size);
  }
}

type Operation = [string, ...number[]];

function apply(array: StaticArray, operation: Operation): void {
  const name = operation[0];
  if (name === 'get') {
    array.get(operation[1]);
  } else if (name === 'insert') {
    array.insert(operation[1], operation[2]);
  } else if (name === 'remove') {
    array.remove(operation[1]);
  }
}

interface Input {
  capacity: number;
  values: number[];
  operations: Operation[];
}

export function run(input: Input, t: Tracer): void {
  const array = new StaticArray(t, input.capacity, input.values);
  for (const operation of input.operations) {
    apply(array, operation);
  }
}
