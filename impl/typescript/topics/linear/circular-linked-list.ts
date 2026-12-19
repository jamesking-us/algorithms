// A circular linked list: the last node links back to the first, so the list has no end.
import type { TracedList, TracedNode, TracedNodes, Tracer } from '#algoviz';

/** A ring of nodes known by its tail. The head is the node after the tail, one step away. */
export class CircularLinkedList {
  private readonly t: Tracer;
  readonly nodes: TracedNodes;
  tail: TracedNode | null = null;
  size = 0;

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = this.t.nodes('ring', 'list');
  }

  /** Add a value before the head: the new node goes in after the tail. */
  pushFront(value: number): void {
    const node = this.nodes.create(value);
    if (this.tail === null) {
      node.next = node; // one node alone links to itself
      this.tail = node;
      this.nodes.pointer('tail', this.tail);
    } else {
      node.next = this.tail.next;
      this.tail.next = node;
    }
    this.size += 1;
  }

  /** Add a value after the tail: the same two links as pushFront, and then the tail moves on to it. */
  pushBack(value: number): void {
    this.pushFront(value);
    this.tail = this.tail!.next;
    this.nodes.pointer('tail', this.tail);
  }

  /** Make the head the tail. Nothing is relinked: only the tail moves one step. */
  rotate(): void {
    if (this.tail !== null) {
      this.tail = this.tail.next;
      this.nodes.pointer('tail', this.tail);
    }
  }

  /** Unlink the node after `prev` and return its value. */
  removeAfter(prev: TracedNode): number {
    const target = prev.next!;
    const value = target.value;
    if (target === prev) {
      this.tail = null;
      this.nodes.pointer('tail', null);
    } else {
      prev.next = target.next;
      if (target === this.tail) {
        this.tail = prev;
        this.nodes.pointer('tail', this.tail);
      }
    }
    this.nodes.free(target);
    this.size -= 1;
    return value;
  }

  /** Remove and return the head's value, or null if the ring is empty. */
  popFront(): number | null {
    if (this.tail === null) {
      return null;
    }
    return this.removeAfter(this.tail);
  }

  /** The values from head to tail, untraced. */
  toArray(): number[] {
    const values: number[] = [];
    if (this.tail !== null) {
      let node = this.tail.next!;
      while (true) {
        values.push(node.peek());
        if (node === this.tail) {
          break;
        }
        node = node.next!;
      }
    }
    return values;
  }
}

/** Count round the ring and remove every `step`-th node until one is left. Returns the survivor's value. */
function josephus(ring: CircularLinkedList, step: number, out: TracedList<number>): number | null {
  if (ring.tail === null) {
    return null;
  }
  let prev = ring.tail;
  while (ring.size > 1) {
    for (let k = 0; k < step - 1; k++) {
      prev = prev.next!;
      ring.nodes.pointer('prev', prev);
    }
    out.append(ring.removeAfter(prev));
  }
  ring.nodes.drop('prev');
  return ring.tail.value;
}

interface Input {
  values: number[];
  operations: [string, ...number[]][];
}

export function run(input: Input, t: Tracer): void {
  const ring = new CircularLinkedList(t);
  for (const value of input.values) {
    ring.pushBack(value);
  }
  let out: TracedList<number> | null = null;
  for (const operation of input.operations) {
    const name = operation[0];
    if (name === 'push_front') {
      ring.pushFront(operation[1]);
    } else if (name === 'push_back') {
      ring.pushBack(operation[1]);
    } else if (name === 'rotate') {
      ring.rotate();
    } else if (name === 'pop_front') {
      ring.popFront();
    } else if (name === 'josephus') {
      if (out === null) {
        out = t.list('removed');
      }
      const survivor = josephus(ring, operation[1], out);
      if (survivor !== null) {
        t.set('survivor', survivor);
      }
    }
  }
}
