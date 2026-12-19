// A singly linked list: nodes that each hold a value and a link to the next node.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

export class SinglyLinkedList {
  private readonly nodes: TracedNodes;
  private head: TracedNode | null = null;
  private tail: TracedNode | null = null;

  constructor(t: Tracer) {
    this.nodes = t.nodes('list', 'list');
  }

  /** Add a value at the head. Constant time. */
  pushFront(value: number): void {
    const node = this.nodes.create(value);
    node.next = this.head;
    this.head = node;
    this.nodes.pointer('head', this.head);
    if (this.tail === null) {
      this.tail = node;
      this.nodes.pointer('tail', this.tail);
    }
  }

  /** Add a value at the tail. Constant time, because the list remembers its tail. */
  pushBack(value: number): void {
    const node = this.nodes.create(value);
    if (this.tail === null) {
      this.head = node;
      this.nodes.pointer('head', this.head);
    } else {
      this.tail.next = node;
    }
    this.tail = node;
    this.nodes.pointer('tail', this.tail);
  }

  /** Return the first node holding the value, or null. Walks from the head. */
  find(value: number): TracedNode | null {
    let cur = this.head;
    this.nodes.pointer('cur', cur);
    while (cur !== null && cur.value !== value) {
      cur = cur.next;
      this.nodes.pointer('cur', cur);
    }
    this.nodes.drop('cur');
    return cur;
  }

  /** Insert a value just after the first node holding `target`. */
  insertAfter(target: number, value: number): boolean {
    const node = this.find(target);
    if (node === null) {
      return false;
    }
    const fresh = this.nodes.create(value);
    fresh.next = node.next; // first, so the rest of the list is never lost
    node.next = fresh;
    if (this.tail === node) {
      this.tail = fresh;
      this.nodes.pointer('tail', this.tail);
    }
    return true;
  }

  /** Unlink and release the first node holding the value. */
  remove(value: number): boolean {
    let prev: TracedNode | null = null;
    let cur = this.head;
    this.nodes.pointer('cur', cur);
    while (cur !== null && cur.value !== value) {
      prev = cur;
      cur = cur.next;
      this.nodes.pointer('prev', prev);
      this.nodes.pointer('cur', cur);
    }
    if (cur !== null) {
      if (prev === null) {
        this.head = cur.next;
        this.nodes.pointer('head', this.head);
      } else {
        prev.next = cur.next;
      }
      if (this.tail === cur) {
        this.tail = prev;
        this.nodes.pointer('tail', this.tail);
      }
      this.nodes.free(cur);
    }
    this.nodes.drop('prev');
    this.nodes.drop('cur');
    return cur !== null;
  }

  /** Reverse the list in place by turning every link around. */
  reverse(): void {
    let prev: TracedNode | null = null;
    let cur = this.head;
    this.tail = this.head;
    this.nodes.pointer('tail', this.tail);
    while (cur !== null) {
      this.nodes.pointer('prev', prev);
      this.nodes.pointer('cur', cur);
      const following: TracedNode | null = cur.next;
      cur.next = prev;
      prev = cur;
      cur = following;
    }
    this.head = prev;
    this.nodes.pointer('head', this.head);
    this.nodes.drop('prev');
    this.nodes.drop('cur');
  }

  /** The values from head to tail, untraced. */
  toArray(): number[] {
    const values: number[] = [];
    let node = this.head;
    while (node !== null) {
      values.push(node.peek());
      node = node.next;
    }
    return values;
  }
}

type Operation = [string, ...number[]];

function apply(items: SinglyLinkedList, operation: Operation): void {
  const name = operation[0];
  if (name === 'push_front') {
    items.pushFront(operation[1]);
  } else if (name === 'push_back') {
    items.pushBack(operation[1]);
  } else if (name === 'find') {
    items.find(operation[1]);
  } else if (name === 'insert_after') {
    items.insertAfter(operation[1], operation[2]);
  } else if (name === 'remove') {
    items.remove(operation[1]);
  } else if (name === 'reverse') {
    items.reverse();
  }
}

export function run(input: { operations: Operation[] }, t: Tracer): void {
  const items = new SinglyLinkedList(t);
  for (const operation of input.operations) {
    apply(items, operation);
  }
}
