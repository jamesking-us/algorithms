// Hopscotch hashing: open addressing in which every key lies within H buckets of its home.
// An insert finds a free bucket further on and hops it back, key by key, into that range.
import type { TracedBuckets, Tracer } from '#algoviz';

/**
 * A set of non-negative integers, one key to a bucket, each within `reach` buckets of its home.
 *
 * Each bucket also shows its key's distance from home, which is always less than `reach`.
 */
export class HopscotchHashSet {
  private readonly t: Tracer;
  private readonly reach: number; // H, the size of a neighbourhood
  private readonly table: TracedBuckets;
  private count = 0;

  constructor(t: Tracer, buckets: number, reach: number) {
    this.t = t;
    this.reach = reach;
    this.table = t.buckets('table', buckets);
  }

  /** The hash function: the first bucket of the key's neighbourhood. */
  home(key: number): number {
    return key % this.table.count();
  }

  private showHome(key: number): number {
    const n = this.table.count();
    const home = this.home(key);
    const last = (home + this.reach - 1) % n;
    this.t.set('hash', `${key} mod ${n} = ${home}: neighbourhood ${home} to ${last}`);
    return home;
  }

  /** The bucket holding the key, or -1. Looks in the key's neighbourhood and nowhere else. */
  find(key: number): number {
    const home = this.showHome(key);
    for (let distance = 0; distance < this.reach; distance++) {
      const bucket = (home + distance) % this.table.count();
      this.table.probe(bucket);
      if (this.table.size(bucket) === 1 && this.table.key(bucket, 0) === key) {
        return bucket;
      }
    }
    return -1;
  }

  contains(key: number): boolean {
    return this.find(key) !== -1;
  }

  /** Add a key. Returns false if it was already there or no free bucket can be brought near. */
  add(key: number): boolean {
    if (this.find(key) !== -1) {
      return false;
    }
    const n = this.table.count();
    if (this.count === n) {
      this.t.note('The table is full');
      return false;
    }
    const home = this.home(key);
    // Linear probing for the nearest free bucket, which may lie outside the neighbourhood.
    let distance = 0;
    let free = home;
    this.table.probe(free);
    while (this.table.size(free) === 1) {
      distance += 1;
      free = (home + distance) % n;
      this.table.probe(free);
    }
    while (distance >= this.reach) {
      this.t.note(`Bucket ${free} is free but ${distance} from home: bring it nearer`);
      const hop = this.hopBack(free);
      if (hop === 0) {
        this.t.note(`No key before bucket ${free} may move into it: the table would have to grow`);
        return false;
      }
      free = (free - hop + n) % n;
      distance -= hop;
    }
    this.table.put(free, key, distance);
    this.count += 1;
    return true;
  }

  /**
   * Move a key from one of the H - 1 buckets before `free` into it, the furthest that may go.
   *
   * A key may move only if it stays within reach of its own home. Returns how far back the
   * free bucket went, or 0 if no key could move.
   */
  private hopBack(free: number): number {
    const n = this.table.count();
    for (let back = this.reach - 1; back > 0; back--) {
      const bucket = (free - back + n) % n;
      this.table.probe(bucket);
      const resident = this.table.key(bucket, 0);
      const moved = this.table.value(bucket, 0)! + back; // its distance from home after the move
      if (moved < this.reach) {
        this.t.note(`Key ${resident} moves from bucket ${bucket} to ${free}, ${moved} from its home`);
        this.table.remove(bucket, 0);
        this.table.put(free, resident, moved);
        return back;
      }
    }
    return 0;
  }

  /** Remove a key. Nothing else moves, and no tombstone is needed. */
  remove(key: number): boolean {
    const bucket = this.find(key);
    if (bucket === -1) {
      return false;
    }
    this.table.remove(bucket, 0);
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

export function run(input: { buckets: number; reach: number; operations: [string, number][] }, t: Tracer): void {
  const keys = new HopscotchHashSet(t, input.buckets, input.reach);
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
