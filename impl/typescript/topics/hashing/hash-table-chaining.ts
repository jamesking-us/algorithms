// A hash table with separate chaining: each bucket holds a list of the keys that hash to it.
import type { TracedBuckets, Tracer } from '#algoviz';

/** A set of non-negative integers. */
export class ChainedHashSet {
  static readonly MAX_LOAD = 1.0; // grow when there are more keys than buckets

  private readonly t: Tracer;
  private readonly table: TracedBuckets;
  private count = 0;

  constructor(t: Tracer, buckets: number) {
    this.t = t;
    this.table = t.buckets('table', buckets);
  }

  /** The hash function: which bucket a key belongs in. */
  bucketOf(key: number): number {
    return key % this.table.count();
  }

  /** Where the key is in the bucket's chain, or -1. Compares one entry at a time. */
  private position(bucket: number, key: number): number {
    for (let i = 0; i < this.table.size(bucket); i++) {
      if (this.table.key(bucket, i) === key) {
        return i;
      }
    }
    return -1;
  }

  /** Hash the key and go to its bucket. */
  private findBucket(key: number): number {
    const bucket = this.bucketOf(key);
    this.t.set('hash', `${key} mod ${this.table.count()} = ${bucket}`);
    this.table.probe(bucket);
    return bucket;
  }

  contains(key: number): boolean {
    const bucket = this.findBucket(key);
    return this.position(bucket, key) !== -1;
  }

  /** Add a key. Returns false if it was already there. */
  add(key: number): boolean {
    const bucket = this.findBucket(key);
    if (this.position(bucket, key) !== -1) {
      return false;
    }
    this.table.put(bucket, key);
    this.count += 1;
    if (this.count > ChainedHashSet.MAX_LOAD * this.table.count()) {
      this.grow();
    }
    return true;
  }

  /** Remove a key. Returns false if it was not there. */
  remove(key: number): boolean {
    const bucket = this.findBucket(key);
    const i = this.position(bucket, key);
    if (i === -1) {
      return false;
    }
    this.table.remove(bucket, i);
    this.count -= 1;
    return true;
  }

  /** Double the number of buckets and put every key in its new bucket. */
  private grow(): void {
    const keys = this.toArray();
    this.t.note('Too full: double the buckets and rehash every key');
    this.table.resize(2 * this.table.count());
    for (const key of keys) {
      this.table.put(this.bucketOf(key), key);
    }
  }

  /** Every key, bucket by bucket, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    for (let bucket = 0; bucket < this.table.count(); bucket++) {
      for (let i = 0; i < this.table.size(bucket); i++) {
        keys.push(this.table.peekKey(bucket, i));
      }
    }
    return keys;
  }
}

export function run(input: { buckets: number; operations: [string, number][] }, t: Tracer): void {
  const keys = new ChainedHashSet(t, input.buckets);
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
