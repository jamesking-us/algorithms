// A stack: last in, first out. Built on an array of fixed capacity.
import type { TracedArray, Tracer } from '#algoviz';

export class Stack {
  private readonly t: Tracer;
  private readonly items: TracedArray;
  private top = -1; // index of the newest value; -1 when the stack is empty

  constructor(t: Tracer, capacity: number) {
    this.t = t;
    this.items = t.array('items', new Array<number>(capacity).fill(0));
  }

  /** Put a value on top. Refused when every slot is in use. */
  push(value: number): boolean {
    if (this.top === this.items.size() - 1) {
      this.t.note('The stack is full: push refused');
      return false;
    }
    this.top += 1;
    this.items.pointer('top', this.top);
    this.items.set(this.top, value);
    this.items.range('in use', 0, this.top);
    return true;
  }

  /** Take the top value off and return it, or null if the stack is empty. */
  pop(): number | null {
    if (this.top === -1) {
      this.t.note('The stack is empty: pop refused');
      return null;
    }
    const value = this.items.get(this.top);
    this.top -= 1; // the value stays in its slot, but the slot is no longer in use
    this.items.pointer('top', this.top);
    this.items.range('in use', 0, this.top);
    return value;
  }

  /** Return the top value without removing it, or null if the stack is empty. */
  peek(): number | null {
    if (this.top === -1) {
      this.t.note('The stack is empty: nothing to peek at');
      return null;
    }
    return this.items.get(this.top);
  }

  /** The values from bottom to top, untraced. */
  toArray(): number[] {
    return this.items.toArray().slice(0, this.top + 1);
  }
}

type Operation = [string, ...number[]];

function apply(stack: Stack, operation: Operation): void {
  const name = operation[0];
  if (name === 'push') {
    stack.push(operation[1]);
  } else if (name === 'pop') {
    stack.pop();
  } else if (name === 'peek') {
    stack.peek();
  }
}

export function run(input: { capacity: number; operations: Operation[] }, t: Tracer): void {
  const stack = new Stack(t, input.capacity);
  for (const operation of input.operations) {
    apply(stack, operation);
  }
}
