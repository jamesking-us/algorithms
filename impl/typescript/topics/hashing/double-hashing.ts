// Double hashing: open addressing in which a second hash function chooses each key's step,
// so keys that collide in their first bucket go on to different buckets.
import type { TracedBuckets, Tracer } from '#algoviz';

/**
 * A set of non-negative integers in a table whose number of buckets is prime.
 *
 * Key k is tried in buckets h1, h1 + h2, h1 + 2*h2, ... (mod m), with h1 = k mod m and
 * h2 = 1 + k mod (m - 1). The step h2 is never 0 and, m being prime, shares no factor with
 * m, so the sequence visits every bucket before it repeats.
 */
export class DoubleHashingSet {
  private readonly t: Tracer;
  private readonly table: TracedBuckets;
  private readonly tombstone: boolean[]; // buckets a key was removed from
  private count = 0;

  constructor(t: Tracer, buckets: number) {
    this.t = t;
    this.table = t.buckets('table', buckets);
    this.tombstone = new Array<boolean>(buckets).fill(false);
  }

  /** The first hash: the bucket a key is tried in first. */
  home(key: number): number {
    return key % this.table.count();
  }

  /** The second hash: how far apart the buckets a key tries are. From 1 to m - 1. */
  step(key: number): number {
    return 1 + (key % (this.table.count() - 1));
  }

  /**
   * Probe the key's sequence of buckets.
   *
   * Returns the bucket holding the key (or -1), and the bucket a new key should go in: the
   * first tombstone passed, otherwise the empty bucket that ended the search; -1 if there is
   * neither.
   */
  private search(key: number): [number, number] {
    const m = this.table.count();
    const home = this.home(key);
    const step = this.step(key);
    this.t.set('h1', `${key} mod ${m} = ${home}`);
    this.t.set('h2', `1 + ${key} mod ${m - 1} = ${step}`);
    let bucket = home;
    let free = -1;
    const sequence: string[] = [];
    for (let i = 0; i < m; i++) {
      this.table.probe(bucket);
      sequence.push(String(bucket));
      this.t.set('probe', `(${home} + ${i} × ${step}) mod ${m} = ${bucket}`);
      this.t.set('sequence', sequence.join(', '));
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
      bucket = (bucket + step) % m;
    }
    this.t.note(`All ${m} buckets probed: there is no empty bucket to stop at`);
    return [-1, free];
  }

  contains(key: number): boolean {
    const [found] = this.search(key);
    return found !== -1;
  }

  /** Add a key. Returns false if it was already there or the table is full. */
  add(key: number): boolean {
    const [found, free] = this.search(key);
    if (found !== -1) {
      return false;
    }
    if (free === -1) {
      this.t.note(`No bucket is free: ${key} cannot be added`);
      return false;
    }
    if (this.tombstone[free]) {
      this.tombstone[free] = false;
      this.table.mark(free, 'idle'); // reuse the tombstone
    }
    this.table.put(free, key);
    this.count += 1;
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
  const keys = new DoubleHashingSet(t, input.buckets);
  t.legend('rejected', 'Tombstone');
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
