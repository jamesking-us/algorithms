// Robin Hood hashing: open addressing where a key far from its home takes the bucket of a
// key that is closer to its own, so that no key ends up much further away than the rest.
import type { TracedBuckets, Tracer } from '#algoviz';

/**
 * A set of non-negative integers in a fixed number of buckets.
 *
 * Each bucket holds at most one key, and with it the key's distance from its home
 * bucket: how many buckets past the one its hash names it had to go.
 */
export class RobinHoodHashSet {
  private readonly t: Tracer;
  private readonly table: TracedBuckets;
  private count = 0;

  constructor(t: Tracer, buckets: number) {
    this.t = t;
    this.table = t.buckets('table', buckets);
  }

  /** The hash function: the bucket a key is tried in first. */
  home(key: number): number {
    return key % this.table.count();
  }

  /** The bucket holding the key, or -1. Stops as soon as the key could not be further on. */
  find(key: number): number {
    let bucket = this.home(key);
    this.t.set('hash', `${key} mod ${this.table.count()} = ${bucket}`);
    let distance = 0;
    while (distance < this.table.count()) {
      this.table.probe(bucket);
      if (this.table.size(bucket) === 0) {
        return -1;
      }
      if (this.table.key(bucket, 0) === key) {
        return bucket;
      }
      if (this.table.value(bucket, 0)! < distance) {
        this.t.note(
          `${this.table.peekKey(bucket, 0)} is nearer its home than ${key} would be here, ` +
            `so ${key} cannot be further on`,
        );
        return -1;
      }
      bucket = (bucket + 1) % this.table.count();
      distance += 1;
    }
    return -1;
  }

  contains(key: number): boolean {
    return this.find(key) !== -1;
  }

  /** Add a key. Returns false if it was already there or the table is full. */
  add(key: number): boolean {
    if (this.count === this.table.count()) {
      this.t.note('The table is full');
      return false;
    }
    let bucket = this.home(key);
    this.t.set('hash', `${key} mod ${this.table.count()} = ${bucket}`);
    let carried = key;
    let distance = 0;
    while (true) {
      this.table.probe(bucket);
      if (this.table.size(bucket) === 0) {
        this.table.put(bucket, carried, distance);
        this.count += 1;
        return true;
      }
      const resident = this.table.key(bucket, 0);
      if (resident === carried) {
        return false;
      }
      const residentDistance = this.table.value(bucket, 0)!;
      if (residentDistance < distance) {
        // Take from the rich and give to the poor: the key further from home gets the bucket.
        this.t.note(
          `${resident} is ${residentDistance} from home and ${carried} is ${distance}: ` +
            `${carried} takes the bucket and ${resident} moves on`,
        );
        this.table.remove(bucket, 0);
        this.table.put(bucket, carried, distance);
        carried = resident;
        distance = residentDistance;
      }
      bucket = (bucket + 1) % this.table.count();
      distance += 1;
    }
  }

  /** Remove a key and close the gap by moving the keys after it one bucket back. */
  remove(key: number): boolean {
    let bucket = this.find(key);
    if (bucket === -1) {
      return false;
    }
    this.table.remove(bucket, 0);
    this.count -= 1;
    let following = (bucket + 1) % this.table.count();
    while (this.table.size(following) === 1 && this.table.value(following, 0)! > 0) {
      const moved = this.table.peekKey(following, 0);
      const distance = this.table.value(following, 0)!;
      this.table.remove(following, 0);
      this.table.put(bucket, moved, distance - 1);
      bucket = following;
      following = (bucket + 1) % this.table.count();
    }
    return true;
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

  /** Each key's distance from home, bucket by bucket, untraced. */
  distances(): number[] {
    const distances: number[] = [];
    for (let bucket = 0; bucket < this.table.count(); bucket++) {
      if (this.table.size(bucket) === 1) {
        distances.push(this.table.value(bucket, 0)!);
      }
    }
    return distances;
  }
}

export function run(input: { buckets: number; operations: [string, number][] }, t: Tracer): void {
  const keys = new RobinHoodHashSet(t, input.buckets);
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
