// Linear hashing: a hash table that grows one bucket at a time. Each overflow splits the
// bucket at the split pointer, which sweeps the table in order, whichever bucket overflowed.
import type { TracedBuckets, Tracer } from '#algoviz';

/**
 * A set of non-negative integers in buckets of `capacity` keys, plus overflow chains.
 *
 * The table starts with `initial` buckets and may grow to `room`. In round `level` the
 * hash is key mod (initial * 2^level); buckets before the split pointer have already been
 * split this round, and their keys are placed by the next round's hash instead.
 */
export class LinearHashTable {
  private readonly t: Tracer;
  private readonly initial: number;
  private readonly capacity: number;
  private level = 0;
  private split = 0; // the next bucket to split
  private readonly table: TracedBuckets;

  constructor(t: Tracer, initial: number, capacity: number, room: number) {
    this.t = t;
    this.initial = initial;
    this.capacity = capacity;
    this.table = t.buckets('table', room);
    t.legend('pivot', 'Next to split');
    this.table.mark(0, 'pivot');
    this.show();
  }

  /** The number of buckets in use. */
  buckets(): number {
    return (this.initial << this.level) + this.split;
  }

  private show(): void {
    this.t.set('level', this.level);
    this.t.set('split pointer', this.split);
    this.t.set('buckets in use', this.buckets());
  }

  /** The key's bucket: by this round's hash, or the next round's if that bucket is already split. */
  address(key: number): number {
    const size = this.initial << this.level;
    let bucket = key % size;
    if (bucket < this.split) {
      bucket = key % (2 * size);
      this.t.set('hash', `${key} mod ${size} = ${key % size}, already split: ${key} mod ${2 * size} = ${bucket}`);
    } else {
      this.t.set('hash', `${key} mod ${size} = ${bucket}`);
    }
    return bucket;
  }

  private find(bucket: number, key: number): boolean {
    this.table.probe(bucket);
    for (let i = 0; i < this.table.size(bucket); i++) {
      if (this.table.key(bucket, i) === key) {
        return true;
      }
    }
    return false;
  }

  contains(key: number): boolean {
    return this.find(this.address(key), key);
  }

  /** Add a key. Returns false if it was already there. An overflow triggers one split. */
  add(key: number): boolean {
    const bucket = this.address(key);
    if (this.find(bucket, key)) {
      return false;
    }
    const overflow = this.table.size(bucket) >= this.capacity;
    this.table.put(bucket, key);
    if (overflow) {
      this.t.note(`Bucket ${bucket} holds more than ${this.capacity} keys: ${key} goes on its overflow chain`);
      this.splitNext();
    }
    return true;
  }

  /** Split the bucket at the split pointer into itself and one new bucket at the end. */
  private splitNext(): void {
    const size = this.initial << this.level;
    if (size + this.split === this.table.count()) {
      this.t.note('There is no room for another bucket, so the table does not grow');
      return;
    }
    const old = this.split;
    const fresh = old + size;
    this.t.note(`Split bucket ${old}, the one at the split pointer: its keys are rehashed mod ${2 * size}, into ${old} or ${fresh}`);
    this.table.probe(old);
    let i = 0;
    while (i < this.table.size(old)) {
      const key = this.table.key(old, i);
      if (key % (2 * size) === fresh) {
        this.table.remove(old, i);
        this.table.put(fresh, key);
      } else {
        i += 1;
      }
    }
    this.table.mark(old, 'idle');
    this.split += 1;
    if (this.split === size) {
      this.level += 1;
      this.split = 0;
      this.t.note(`Every bucket of the round is split: the table has ${2 * size} buckets and the pointer goes back to 0`);
    }
    this.table.mark(this.split, 'pivot');
    this.show();
  }

  /** Every key, bucket by bucket, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    for (let bucket = 0; bucket < this.buckets(); bucket++) {
      for (let i = 0; i < this.table.size(bucket); i++) {
        keys.push(this.table.peekKey(bucket, i));
      }
    }
    return keys;
  }
}

interface Input {
  buckets: number;
  capacity: number;
  room: number;
  operations: [string, number][];
}

export function run(input: Input, t: Tracer): void {
  const table = new LinearHashTable(t, input.buckets, input.capacity, input.room);
  for (const [name, key] of input.operations) {
    if (name === 'add') {
      table.add(key);
    } else if (name === 'contains') {
      table.contains(key);
    }
  }
}
