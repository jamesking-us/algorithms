// A circular buffer: a queue in a fixed array whose two ends wrap around to the start.
import type { TracedArray, Tracer } from '#algoviz';

export class CircularBuffer {
  private readonly t: Tracer;
  private readonly capacity: number;
  private readonly items: TracedArray;
  private head = 0; // index of the oldest value: the next to leave
  private tail = 0; // index of the slot the next value goes into
  private count = 0;

  constructor(t: Tracer, capacity: number) {
    this.t = t;
    this.capacity = capacity;
    this.items = t.array('items', new Array<number>(capacity).fill(0));
    this.items.pointer('head', this.head);
    this.items.pointer('tail', this.tail);
    this.t.set('count', this.count);
  }

  /** Store a value at the tail. Refused when every slot is in use. */
  enqueue(value: number): boolean {
    if (this.count === this.capacity) {
      this.t.note('The buffer is full: enqueue refused');
      return false;
    }
    this.items.set(this.tail, value);
    this.items.mark(this.tail, 'active');
    this.tail = (this.tail + 1) % this.capacity; // past the last slot comes slot 0
    this.items.pointer('tail', this.tail);
    this.count += 1;
    this.t.set('count', this.count);
    return true;
  }

  /** Take the oldest value from the head and return it, or null if the buffer is empty. */
  dequeue(): number | null {
    if (this.count === 0) {
      this.t.note('The buffer is empty: dequeue refused');
      return null;
    }
    const value = this.items.get(this.head);
    this.items.mark(this.head, 'idle');
    this.head = (this.head + 1) % this.capacity;
    this.items.pointer('head', this.head);
    this.count -= 1;
    this.t.set('count', this.count);
    return value;
  }

  /** The values from oldest to newest, untraced. */
  toArray(): number[] {
    const values = this.items.toArray();
    const result: number[] = [];
    for (let k = 0; k < this.count; k++) {
      result.push(values[(this.head + k) % this.capacity]);
    }
    return result;
  }
}

type Operation = [string, ...number[]];

function apply(buffer: CircularBuffer, operation: Operation): void {
  const name = operation[0];
  if (name === 'enqueue') {
    buffer.enqueue(operation[1]);
  } else if (name === 'dequeue') {
    buffer.dequeue();
  }
}

export function run(input: { capacity: number; operations: Operation[] }, t: Tracer): void {
  const buffer = new CircularBuffer(t, input.capacity);
  for (const operation of input.operations) {
    apply(buffer, operation);
  }
}
