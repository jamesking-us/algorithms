// An LRU cache: a hash table finds a key at once, and a doubly linked list keeps the keys
// in order of use, so the least recently used one can be evicted when the cache is full.
import type { TracedBuckets, TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * At most `capacity` keys with their values. Keys and values are integers.
 *
 * A table entry holds a key, its value and the key's node in the list. The traced table
 * shows the first two; the nodes are kept beside it in `nodeAt`.
 */
export class LruCache {
  private readonly t: Tracer;
  private readonly capacity: number;
  private size = 0;
  private readonly table: TracedBuckets;
  // nodeAt[bucket][i] is the node that goes with entry i of the bucket.
  private readonly nodeAt: TracedNode[][];
  private readonly nodes: TracedNodes;
  private head: TracedNode | null = null; // the most recently used key
  private tail: TracedNode | null = null; // the least recently used key

  constructor(t: Tracer, capacity: number, buckets: number) {
    this.t = t;
    this.capacity = capacity;
    this.table = t.buckets('table', buckets);
    this.nodeAt = Array.from({ length: buckets }, (): TracedNode[] => []);
    this.nodes = t.nodes('list', 'list');
  }

  /** Hash the key and go to its bucket. */
  private findBucket(key: number): number {
    const bucket = key % this.table.count();
    this.t.set('hash', `${key} mod ${this.table.count()} = ${bucket}`);
    this.table.probe(bucket);
    return bucket;
  }

  /** Where the key is in the bucket's chain, or -1. */
  private position(bucket: number, key: number): number {
    for (let i = 0; i < this.table.size(bucket); i++) {
      if (this.table.key(bucket, i) === key) {
        return i;
      }
    }
    return -1;
  }

  /** The value cached for a key, or null. A hit makes the key the most recently used. */
  get(key: number): number | null {
    const bucket = this.findBucket(key);
    const i = this.position(bucket, key);
    if (i === -1) {
      this.t.note(`Miss: ${key} is not in the cache`);
      return null;
    }
    this.moveToFront(this.nodeAt[bucket][i]);
    return this.table.value(bucket, i);
  }

  /** Cache a value for a key, making the key the most recently used. */
  put(key: number, value: number): void {
    const bucket = this.findBucket(key);
    const i = this.position(bucket, key);
    if (i !== -1) {
      this.table.setValue(bucket, i, value);
      this.moveToFront(this.nodeAt[bucket][i]);
      return;
    }
    this.table.put(bucket, key, value);
    const node = this.nodes.create(key);
    this.nodeAt[bucket].push(node);
    this.pushFront(node);
    this.size += 1;
    if (this.size > this.capacity) {
      this.evict();
    }
  }

  /** Link a new node in before the head. */
  private pushFront(node: TracedNode): void {
    if (this.head === null) {
      this.tail = node;
      this.nodes.pointer('tail', this.tail);
    } else {
      node.next = this.head;
      this.head.prev = node;
    }
    this.head = node;
    this.nodes.pointer('head', this.head);
  }

  /** Unlink a node from where it is and link it in before the head. Nothing is searched for. */
  private moveToFront(node: TracedNode): void {
    if (node === this.head) {
      return;
    }
    const before = node.prev!;
    const after = node.next;
    before.next = after;
    if (after === null) {
      this.tail = before;
      this.nodes.pointer('tail', this.tail);
    } else {
      after.prev = before;
    }
    node.prev = null;
    node.next = this.head;
    this.head!.prev = node;
    this.head = node;
    this.nodes.pointer('head', this.head);
  }

  /** Drop the least recently used key: the one in the tail node. */
  private evict(): void {
    this.t.note('One key too many: evict the least recently used, at the tail');
    const node = this.tail!;
    const key = node.value;
    const bucket = this.findBucket(key);
    const i = this.position(bucket, key);
    this.table.remove(bucket, i);
    this.nodeAt[bucket].splice(i, 1);
    this.tail = node.prev;
    this.nodes.pointer('tail', this.tail);
    if (this.tail === null) {
      this.head = null;
      this.nodes.pointer('head', this.head);
    } else {
      this.tail.next = null;
    }
    this.nodes.free(node);
    this.size -= 1;
  }

  /** The keys from most to least recently used, untraced. */
  keys(): number[] {
    const keys: number[] = [];
    let node = this.head;
    while (node !== null) {
      keys.push(node.peek());
      node = node.next;
    }
    return keys;
  }

  /** Every [key, value] pair in the table, bucket by bucket, untraced. */
  items(): [number, number | null][] {
    const items: [number, number | null][] = [];
    for (let bucket = 0; bucket < this.table.count(); bucket++) {
      for (let i = 0; i < this.table.size(bucket); i++) {
        items.push([this.table.peekKey(bucket, i), this.table.value(bucket, i)]);
      }
    }
    return items;
  }
}

interface Input {
  capacity: number;
  buckets: number;
  operations: [string, ...number[]][];
}

export function run(input: Input, t: Tracer): void {
  const cache = new LruCache(t, input.capacity, input.buckets);
  for (const operation of input.operations) {
    if (operation[0] === 'get') {
      cache.get(operation[1]);
    } else if (operation[0] === 'put') {
      cache.put(operation[1], operation[2]);
    }
  }
}
