// A doubly linked list: nodes that each hold a value and links to both neighbours.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

export class DoublyLinkedList {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private head: TracedNode | null = null;
  private tail: TracedNode | null = null;

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('list', 'list');
  }

  /** Add a value at the head. Constant time. */
  pushFront(value: number): void {
    const node = this.nodes.create(value);
    if (this.head === null) {
      this.tail = node;
      this.nodes.pointer('tail', this.tail);
    } else {
      node.next = this.head; // the new node's own link first
      this.head.prev = node;
    }
    this.head = node;
    this.nodes.pointer('head', this.head);
  }

  /** Add a value at the tail. Constant time. */
  pushBack(value: number): void {
    const node = this.nodes.create(value);
    if (this.tail === null) {
      this.head = node;
      this.nodes.pointer('head', this.head);
    } else {
      node.prev = this.tail; // the new node's own link first
      this.tail.next = node;
    }
    this.tail = node;
    this.nodes.pointer('tail', this.tail);
  }

  /** Remove the head and return its value, or null if the list is empty. Constant time. */
  popFront(): number | null {
    const node = this.head;
    if (node === null) {
      this.t.note('The list is empty: nothing to pop');
      return null;
    }
    const value = node.value;
    this.unlink(node);
    return value;
  }

  /** Remove the tail and return its value, or null if the list is empty. Constant time. */
  popBack(): number | null {
    const node = this.tail;
    if (node === null) {
      this.t.note('The list is empty: nothing to pop');
      return null;
    }
    const value = node.value;
    this.unlink(node);
    return value;
  }

  /** Walk from the head to the first node holding the value. Leaves `cur` showing. */
  find(value: number): TracedNode | null {
    let cur = this.head;
    this.nodes.pointer('cur', cur);
    while (cur !== null && cur.value !== value) {
      cur = cur.next;
      this.nodes.pointer('cur', cur);
    }
    return cur;
  }

  /** Insert a value just after the first node holding `target`. */
  insertAfter(target: number, value: number): boolean {
    const node = this.find(target);
    if (node !== null) {
      const fresh = this.nodes.create(value);
      const after = node.next;
      fresh.prev = node; // the new node's two links first:
      fresh.next = after; // so far nothing in the list has changed
      node.next = fresh;
      if (after === null) {
        this.tail = fresh;
        this.nodes.pointer('tail', this.tail);
      } else {
        after.prev = fresh;
      }
    }
    this.nodes.drop('cur');
    return node !== null;
  }

  /** Unlink and release the first node holding the value. */
  remove(value: number): boolean {
    const node = this.find(value);
    if (node !== null) {
      this.unlink(node);
    }
    this.nodes.drop('cur');
    return node !== null;
  }

  /** Take a node out of the list. It knows both neighbours, so nothing is searched for. */
  unlink(node: TracedNode): void {
    const before = node.prev;
    const after = node.next;
    if (before === null) {
      this.head = after;
      this.nodes.pointer('head', this.head);
    } else {
      before.next = after;
    }
    if (after === null) {
      this.tail = before;
      this.nodes.pointer('tail', this.tail);
    } else {
      after.prev = before;
    }
    this.nodes.free(node);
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

function apply(items: DoublyLinkedList, operation: Operation): void {
  const name = operation[0];
  if (name === 'push_front') {
    items.pushFront(operation[1]);
  } else if (name === 'push_back') {
    items.pushBack(operation[1]);
  } else if (name === 'pop_front') {
    items.popFront();
  } else if (name === 'pop_back') {
    items.popBack();
  } else if (name === 'insert_after') {
    items.insertAfter(operation[1], operation[2]);
  } else if (name === 'remove') {
    items.remove(operation[1]);
  }
}

export function run(input: { operations: Operation[] }, t: Tracer): void {
  const items = new DoublyLinkedList(t);
  for (const operation of input.operations) {
    apply(items, operation);
  }
}
