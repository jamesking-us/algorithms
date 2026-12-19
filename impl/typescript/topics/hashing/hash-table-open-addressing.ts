// A hash table with open addressing: every key lives in the bucket array itself, and a
// collision is resolved by trying the next bucket (linear probing).
import type { TracedBuckets, Tracer } from '#algoviz';

/** A set of non-negative integers. */
export class LinearProbingHashSet {
  static readonly MAX_LOAD = 0.5; // grow when more than half the buckets hold a key or a tombstone

  private readonly t: Tracer;
  private readonly table: TracedBuckets;
  private tombstone: boolean[]; // buckets a key was removed from
  private count = 0; // keys
  private used = 0; // keys and tombstones

  constructor(t: Tracer, buckets: number) {
    this.t = t;
    this.table = t.buckets('table', buckets);
    this.tombstone = new Array<boolean>(buckets).fill(false);
  }

  /** The hash function: the bucket a key is tried in first, its home. */
  bucketOf(key: number): number {
    return key % this.table.count();
  }

  /**
   * Probe bucket after bucket from the key's home.
   *
   * Returns the bucket holding the key (or -1), and the bucket a new key should go in:
   * the first tombstone passed, otherwise the empty bucket that ended the search.
   */
  private search(key: number): [number, number] {
    let bucket = this.bucketOf(key);
    this.t.set('hash', `${key} mod ${this.table.count()} = ${bucket}`);
    let free = -1;
    while (true) {
      this.table.probe(bucket);
      if (this.table.size(bucket) === 1) {
        if (this.table.key(bucket, 0) === key) {
          return [bucket, free];
        }
      } else if (this.tombstone[bucket]) {
        this.t.note('A tombstone: a key was removed here, so the search goes on');
        if (free === -1) {
          free = bucket;
        }
      } else {
        return [-1, free !== -1 ? free : bucket]; // an empty bucket ends the search
      }
      bucket = (bucket + 1) % this.table.count();
    }
  }

  contains(key: number): boolean {
    const [found] = this.search(key);
    return found !== -1;
  }

  /** Add a key. Returns false if it was already there. */
  add(key: number): boolean {
    const [found, free] = this.search(key);
    if (found !== -1) {
      return false;
    }
    if (this.tombstone[free]) {
      this.tombstone[free] = false;
      this.table.mark(free, 'idle'); // reuse the tombstone
    } else {
      this.used += 1;
    }
    this.table.put(free, key);
    this.count += 1;
    if (this.used > LinearProbingHashSet.MAX_LOAD * this.table.count()) {
      this.grow();
    }
    return true;
  }

  /** Remove a key, leaving a tombstone. Returns false if it was not there. */
  remove(key: number): boolean {
    const [found] = this.search(key);
    if (found === -1) {
      return false;
    }
    this.table.remove(found, 0);
    this.table.mark(found, 'rejected');
    this.tombstone[found] = true;
    this.count -= 1;
    return true;
  }

  /** Double the number of buckets and put every key back. Tombstones are not kept. */
  private grow(): void {
    const keys = this.toArray();
    this.t.note('More than half used: double the buckets and rehash every key');
    this.table.resize(2 * this.table.count());
    this.tombstone = new Array<boolean>(this.table.count()).fill(false);
    this.used = keys.length;
    for (const key of keys) {
      let bucket = this.bucketOf(key);
      while (this.table.size(bucket) === 1) {
        bucket = (bucket + 1) % this.table.count();
      }
      this.table.put(bucket, key);
    }
  }

  /** Every key, bucket by bucket, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    for (let bucket = 0; bucket < this.table.count(); bucket++) {
      if (this.table.size(bucket) === 1) {
        keys.push(this.table.peekKey(bucket, 0));
      }
    }
    return keys;
  }
}

export function run(input: { buckets: number; operations: [string, number][] }, t: Tracer): void {
  const keys = new LinearProbingHashSet(t, input.buckets);
  for (const [name, key] of input.operations) {
    if (name === 'add') {
      keys.add(key);
    } else if (name === 'contains') {
      keys.contains(key);
    } else if (name === 'remove') {
      keys.remove(key);
    }
  }
}
