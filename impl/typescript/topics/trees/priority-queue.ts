// A priority queue: items wait with a priority, and the one whose priority comes first is the next out.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Items, numbered from 0, each waiting with a priority, on a binary heap of fixed capacity.
 *
 * Slot i of the heap holds priority[i] and, beside it, the item it belongs to, itemAt[i].
 * position[item] is the slot an item is in, or -1: it is what lets changePriority find an item.
 */
class PriorityQueue {
  private readonly t: Tracer;
  private readonly capacity: number;
  private readonly highestFirst: boolean;
  size = 0;
  private readonly priority: TracedArray;
  private readonly itemAt: number[];
  private readonly position: TracedArray;

  /** An empty queue for items 0..itemLimit-1. The highest priority is served first, or the lowest. */
  constructor(t: Tracer, capacity: number, highestFirst: boolean, itemLimit: number) {
    this.t = t;
    this.capacity = capacity;
    this.highestFirst = highestFirst;
    this.priority = t.array('priority', new Array<number>(capacity).fill(0), 'heap');
    this.itemAt = new Array<number>(capacity).fill(0);
    this.position = t.array('position', new Array<number>(itemLimit).fill(-1));
    this.priority.range('heap', 0, -1);
    this.t.set('size', this.size);
  }

  /** Add an item that is not in the queue. Refused when the queue is full. */
  push(item: number, priority: number): boolean {
    if (this.size === this.capacity) {
      this.t.note('The queue is full: push refused');
      return false;
    }
    const slot = this.size;
    this.priority.set(slot, priority);
    this.itemAt[slot] = item;
    this.position.set(item, slot);
    this.size += 1;
    this.priority.range('heap', 0, this.size - 1);
    this.t.set('size', this.size);
    this.siftUp(slot);
    return true;
  }

  /** The item that would be served next and its priority, or null if the queue is empty. */
  peek(): [number, number] | null {
    if (this.size === 0) {
      this.t.note('The queue is empty: nothing to peek at');
      return null;
    }
    const item = this.itemAt[0];
    const priority = this.priority.get(0);
    this.t.set('first', `item ${item}, priority ${priority}`);
    return [item, priority];
  }

  /** Remove and return the item that is served next and its priority, or null if the queue is empty. */
  pop(): [number, number] | null {
    if (this.size === 0) {
      this.t.note('The queue is empty: pop refused');
      return null;
    }
    const item = this.itemAt[0];
    const priority = this.priority.get(0);
    this.t.set('popped', `item ${item}, priority ${priority}`);
    const last = this.size - 1;
    if (last > 0) {
      this.swap(0, last); // the last leaf takes the root's place
    }
    this.size -= 1;
    this.priority.range('heap', 0, this.size - 1);
    this.priority.set(last, 0);
    this.position.set(item, -1);
    this.t.set('size', this.size);
    this.siftDown(0);
    return [item, priority];
  }

  /** Give a waiting item a new priority and move it to where it now belongs. */
  changePriority(item: number, priority: number): boolean {
    const slot = item >= 0 && item < this.position.size() ? this.position.get(item) : -1;
    if (slot === -1) {
      this.t.note(`Item ${item} is not in the queue: nothing changes`);
      return false;
    }
    const old = this.priority.get(slot);
    this.priority.set(slot, priority);
    if ((priority > old) === this.highestFirst) {
      this.siftUp(slot); // it is now served sooner than before
    } else {
      this.siftDown(slot);
    }
    return true;
  }

  /** Is the priority in slot i served before the one in slot j? */
  private before(i: number, j: number): boolean {
    if (this.highestFirst) {
      return this.priority.less(j, i);
    }
    return this.priority.less(i, j);
  }

  /** Exchange two slots: the priorities, the items beside them, and the items' recorded positions. */
  private swap(i: number, j: number): void {
    this.priority.swap(i, j);
    const held = this.itemAt[i];
    this.itemAt[i] = this.itemAt[j];
    this.itemAt[j] = held;
    this.position.set(this.itemAt[i], i);
    this.position.set(this.itemAt[j], j);
  }

  /** Let slot i rise while it is served before its parent. */
  private siftUp(i: number): void {
    while (i > 0) {
      const parent = Math.floor((i - 1) / 2);
      if (!this.before(i, parent)) {
        break;
      }
      this.swap(i, parent);
      i = parent;
    }
  }

  /** Let slot i sink until neither child is served before it. */
  private siftDown(i: number): void {
    while (2 * i + 1 < this.size) {
      let child = 2 * i + 1;
      if (child + 1 < this.size && this.before(child + 1, child)) {
        child += 1; // the child that is served first
      }
      if (!this.before(child, i)) {
        break;
      }
      this.swap(i, child);
      i = child;
    }
  }

  /** The waiting (item, priority) pairs in heap order, untraced. */
  toArray(): [number, number][] {
    const priorities = this.priority.toArray();
    const pairs: [number, number][] = [];
    for (let i = 0; i < this.size; i++) {
      pairs.push([this.itemAt[i], priorities[i]]);
    }
    return pairs;
  }
}

/** Merge sorted lists into one: keep the head of every list in a queue and always take the smallest. */
function mergeSorted(lists: readonly number[][], t: Tracer): number[] {
  const starts: number[] = []; // where each list begins in the row that shows them end to end
  const row: number[] = [];
  for (const values of lists) {
    starts.push(row.length);
    row.push(...values);
  }
  const source = t.array('lists', row);
  for (let k = 0; k < lists.length; k++) {
    if (lists[k].length > 0) {
      source.range(`list ${k}`, starts[k], starts[k] + lists[k].length - 1);
    }
  }
  const queue = new PriorityQueue(t, lists.length, false, lists.length);
  const merged = t.list('merged');
  const taken = new Array<number>(lists.length).fill(0); // how many values have been taken from each list
  for (let k = 0; k < lists.length; k++) {
    if (lists[k].length > 0) {
      const head = source.get(starts[k]);
      source.mark(starts[k], 'active');
      queue.push(k, head);
    }
  }
  while (queue.size > 0) {
    const [k, value] = queue.pop()!;
    const at = starts[k] + taken[k]; // where the value just taken sits in the row
    source.mark(at, 'path');
    merged.append(value);
    taken[k] += 1;
    if (taken[k] < lists[k].length) {
      const head = source.get(at + 1); // the next head of the same list
      source.mark(at + 1, 'active');
      queue.push(k, head);
    }
  }
  return merged.toArray();
}

type Operation = [string, ...number[]];

interface Input {
  lists?: number[][];
  operations: Operation[];
  capacity: number;
  first: string;
}

export function run(input: Input, t: Tracer): void {
  if (input.lists !== undefined) {
    mergeSorted(input.lists, t);
    return;
  }
  const operations = input.operations;
  const pushes = operations.filter((operation) => operation[0] === 'push').length;
  const queue = new PriorityQueue(t, input.capacity, input.first === 'highest', pushes);
  let nextItem = 0; // each push gets the next item number, like a ticket
  for (const operation of operations) {
    const name = operation[0];
    if (name === 'push') {
      queue.push(nextItem, operation[1]);
      nextItem += 1;
    } else if (name === 'pop') {
      queue.pop();
    } else if (name === 'peek') {
      queue.peek();
    } else if (name === 'change_priority') {
      queue.changePriority(operation[1], operation[2]);
    }
  }
}
