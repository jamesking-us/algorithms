// An LFU cache: when it is full, it evicts the key that has been used least often, and among
// those the one that has gone longest without being used. Every operation takes constant time.
import type { TracedBuckets, TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * At most `capacity` keys with their values, for a capacity of at least 1. Keys and values are integers.
 *
 * A table entry holds a key, its value, how often the key has been used, and the key's node.
 * The traced table shows the first two; the others are kept beside it in `usesAt` and `nodeAt`.
 *
 * For every number of uses there is a doubly linked list of the keys used that often, from
 * the least to the most recently used. Each list starts with a header node that holds no
 * key, so that linking and unlinking never meet an empty list: `newer` links lead from the
 * header down the list and `parent` links lead back.
 */
export class LfuCache {
  private readonly t: Tracer;
  private readonly capacity: number;
  private size = 0;
  private readonly table: TracedBuckets;
  // usesAt[bucket][i] and nodeAt[bucket][i] go with entry i of the bucket.
  private readonly usesAt: number[][];
  private readonly nodeAt: TracedNode[][];
  private readonly nodes: TracedNodes;
  private readonly headers: TracedNode[] = []; // headers[u - 1] starts the list of the keys used u times
  private readonly last: TracedNode[] = []; // last[u - 1] ends that list: its header, while the list is empty
  private least = 0; // the smallest number of uses of any key in the cache

  constructor(t: Tracer, capacity: number, buckets: number) {
    this.t = t;
    this.capacity = capacity;
    this.table = t.buckets('table', buckets);
    this.usesAt = Array.from({ length: buckets }, (): number[] => []);
    this.nodeAt = Array.from({ length: buckets }, (): TracedNode[] => []);
    this.nodes = t.nodes('lists', 'tree');
    this.addList();
  }

  /** Start the list for one more use than the longest-used key has had so far. */
  private addList(): void {
    const uses = this.headers.length + 1;
    const header = this.nodes.create(uses, `×${uses}`);
    this.headers.push(header);
    this.last.push(header);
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

  /** The value cached for a key, or null. A hit counts as one more use of the key. */
  get(key: number): number | null {
    const bucket = this.findBucket(key);
    const i = this.position(bucket, key);
    if (i === -1) {
      this.t.note(`Miss: ${key} is not in the cache`);
      return null;
    }
    this.use(bucket, i);
    return this.table.value(bucket, i);
  }

  /** Cache a value for a key. Changing the value of a cached key counts as a use of it. */
  put(key: number, value: number): void {
    const bucket = this.findBucket(key);
    const i = this.position(bucket, key);
    if (i !== -1) {
      this.table.setValue(bucket, i, value);
      this.use(bucket, i);
      return;
    }
    if (this.size === this.capacity) {
      this.evict(); // before the new key goes in: with its single use, it would be the victim itself
    }
    this.table.put(bucket, key, value);
    const node = this.nodes.create(key);
    this.usesAt[bucket].push(1);
    this.nodeAt[bucket].push(node);
    this.append(node, 1);
    this.setLeast(1);
    this.size += 1;
  }

  /** Count one more use of an entry: move its node to the end of the next list. */
  private use(bucket: number, i: number): void {
    const node = this.nodeAt[bucket][i];
    const uses = this.usesAt[bucket][i];
    const before = node.parent!;
    const after = node.child('newer');
    if (uses === this.headers.length) {
      this.addList();
    }
    this.append(node, uses + 1); // join the next list first, then close the gap in the old one
    this.closeGap(before, after, uses);
    if (after !== null) {
      node.setChild('newer', null);
    }
    this.usesAt[bucket][i] = uses + 1;
    if (uses === this.least && this.last[uses - 1] === this.headers[uses - 1]) {
      this.setLeast(uses + 1); // that was the last of the least used keys
    }
  }

  /** Remember the smallest number of uses of any key. */
  private setLeast(uses: number): void {
    if (uses !== this.least) {
      this.least = uses;
      this.t.set('least uses', uses);
    }
  }

  /** Link a node in at the end of the list for `uses`: it is the most recently used key there. */
  private append(node: TracedNode, uses: number): void {
    const last = this.last[uses - 1];
    last.setChild('newer', node);
    node.parent = last;
    this.last[uses - 1] = node;
  }

  /** Join the two neighbours of a node that leaves the list for `uses`. Nothing is searched for. */
  private closeGap(before: TracedNode, after: TracedNode | null, uses: number): void {
    before.setChild('newer', after);
    if (after === null) {
      this.last[uses - 1] = before;
    } else {
      after.parent = before;
    }
  }

  /** Drop the first key of the list for the smallest number of uses. */
  private evict(): void {
    this.t.note('The cache is full: of the keys used least often, evict the least recently used');
    const node = this.headers[this.least - 1].child('newer')!;
    node.mark('rejected');
    const key = node.value;
    const bucket = this.findBucket(key);
    const i = this.position(bucket, key);
    this.table.remove(bucket, i);
    this.usesAt[bucket].splice(i, 1);
    this.nodeAt[bucket].splice(i, 1);
    this.closeGap(this.headers[this.least - 1], node.child('newer'), this.least);
    this.nodes.free(node);
    this.size -= 1;
  }

  /** For each number of uses from 1 up, its keys from least to most recently used. Untraced. */
  keysByUse(): number[][] {
    const lists: number[][] = [];
    for (const header of this.headers) {
      const keys: number[] = [];
      let node = header.child('newer');
      while (node !== null) {
        keys.push(node.peek());
        node = node.child('newer');
      }
      lists.push(keys);
    }
    return lists;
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
  const cache = new LfuCache(t, input.capacity, input.buckets);
  for (const operation of input.operations) {
    if (operation[0] === 'get') {
      cache.get(operation[1]);
    } else if (operation[0] === 'put') {
      cache.put(operation[1], operation[2]);
    }
  }
}
