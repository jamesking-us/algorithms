// A queue: first in, first out. Built on singly linked nodes, it never fills up.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

export class Queue {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private front: TracedNode | null = null; // the oldest value: the next to leave
  private back: TracedNode | null = null; // the newest value

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('list', 'list');
  }

  /** Add a value at the back. Constant time. */
  enqueue(value: number): void {
    const node = this.nodes.create(value);
    if (this.back === null) {
      this.front = node;
      this.nodes.pointer('front', this.front);
    } else {
      this.back.next = node;
    }
    this.back = node;
    this.nodes.pointer('back', this.back);
  }

  /** Remove the value at the front and return it, or null if the queue is empty. */
  dequeue(): number | null {
    const node = this.front;
    if (node === null) {
      this.t.note('The queue is empty: dequeue refused');
      return null;
    }
    const value = node.value;
    this.front = node.next;
    this.nodes.pointer('front', this.front);
    if (this.front === null) {
      this.back = null;
      this.nodes.pointer('back', this.back);
    }
    this.nodes.free(node);
    return value;
  }

  /** Return the value at the front without removing it, or null if the queue is empty. */
  peek(): number | null {
    if (this.front === null) {
      this.t.note('The queue is empty: nothing to peek at');
      return null;
    }
    return this.front.value;
  }

  /** The values from front to back, untraced. */
  toArray(): number[] {
    const values: number[] = [];
    let node = this.front;
    while (node !== null) {
      values.push(node.peek());
      node = node.next;
    }
    return values;
  }
}

type Operation = [string, ...number[]];

function apply(queue: Queue, operation: Operation): void {
  const name = operation[0];
  if (name === 'enqueue') {
    queue.enqueue(operation[1]);
  } else if (name === 'dequeue') {
    queue.dequeue();
  } else if (name === 'peek') {
    queue.peek();
  }
}

export function run(input: { operations: Operation[] }, t: Tracer): void {
  const queue = new Queue(t);
  for (const operation of input.operations) {
    apply(queue, operation);
  }
}
