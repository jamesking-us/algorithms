// A deque (double-ended queue): values go in and out at both ends of a circular array.
import type { TracedArray, Tracer } from '#algoviz';

export class Deque {
  private readonly t: Tracer;
  private readonly capacity: number;
  private readonly items: TracedArray;
  private front = 0; // index of the first value
  private back = 0; // index of the slot just past the last value
  private count = 0;

  constructor(t: Tracer, capacity: number) {
    this.t = t;
    this.capacity = capacity;
    this.items = t.array('items', new Array<number>(capacity).fill(0));
    this.items.pointer('front', this.front);
    this.items.pointer('back', this.back);
    this.t.set('count', this.count);
  }

  /** Add a value at the back. Refused when every slot is in use. */
  pushBack(value: number): boolean {
    if (this.count === this.capacity) {
      this.t.note('The deque is full: push refused');
      return false;
    }
    this.items.set(this.back, value);
    this.items.mark(this.back, 'active');
    this.back = (this.back + 1) % this.capacity;
    this.items.pointer('back', this.back);
    this.count += 1;
    this.t.set('count', this.count);
    return true;
  }

  /** Add a value at the front. Refused when every slot is in use. */
  pushFront(value: number): boolean {
    if (this.count === this.capacity) {
      this.t.note('The deque is full: push refused');
      return false;
    }
    this.front = (this.front - 1 + this.capacity) % this.capacity; // before slot 0 comes the last slot
    this.items.pointer('front', this.front);
    this.items.set(this.front, value);
    this.items.mark(this.front, 'active');
    this.count += 1;
    this.t.set('count', this.count);
    return true;
  }

  /** Remove the first value and return it, or null if the deque is empty. */
  popFront(): number | null {
    if (this.count === 0) {
      this.t.note('The deque is empty: pop refused');
      return null;
    }
    const value = this.items.get(this.front);
    this.items.mark(this.front, 'idle');
    this.front = (this.front + 1) % this.capacity;
    this.items.pointer('front', this.front);
    this.count -= 1;
    this.t.set('count', this.count);
    return value;
  }

  /** Remove the last value and return it, or null if the deque is empty. */
  popBack(): number | null {
    if (this.count === 0) {
      this.t.note('The deque is empty: pop refused');
      return null;
    }
    this.back = (this.back - 1 + this.capacity) % this.capacity;
    this.items.pointer('back', this.back);
    const value = this.items.get(this.back);
    this.items.mark(this.back, 'idle');
    this.count -= 1;
    this.t.set('count', this.count);
    return value;
  }

  /** The values from front to back, untraced. */
  toArray(): number[] {
    const values = this.items.toArray();
    const result: number[] = [];
    for (let k = 0; k < this.count; k++) {
      result.push(values[(this.front + k) % this.capacity]);
    }
    return result;
  }
}

type Operation = [string, ...number[]];

function apply(deque: Deque, operation: Operation): void {
  const name = operation[0];
  if (name === 'push_front') {
    deque.pushFront(operation[1]);
  } else if (name === 'push_back') {
    deque.pushBack(operation[1]);
  } else if (name === 'pop_front') {
    deque.popFront();
  } else if (name === 'pop_back') {
    deque.popBack();
  }
}

export function run(input: { capacity: number; operations: Operation[] }, t: Tracer): void {
  const deque = new Deque(t, input.capacity);
  for (const operation of input.operations) {
    apply(deque, operation);
  }
}
