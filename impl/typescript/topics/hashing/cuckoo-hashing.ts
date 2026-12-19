// Cuckoo hashing: two tables and two hash functions. Every key is in one of its two homes,
// so a lookup reads at most two buckets; an insert makes room by pushing a key to its other home.
import type { TracedBuckets, Tracer } from '#algoviz';

/** A set of non-negative integers in two tables of the same size, one key to a bucket. */
export class CuckooHashSet {
  static readonly MAX_MOVES = 6; // placements one insert may make before the tables are rebuilt

  private readonly t: Tracer;
  private readonly tables: TracedBuckets[];
  private count = 0;

  constructor(t: Tracer, buckets: number) {
    this.t = t;
    this.tables = [t.buckets('first table', buckets), t.buckets('second table', buckets)];
  }

  /** The number of buckets in each table. */
  buckets(): number {
    return this.tables[0].count();
  }

  /** The two hash functions: a key's home in the first table (0) and in the second (1). */
  home(which: number, key: number): number {
    if (which === 0) {
      return key % this.buckets();
    }
    return Math.floor(key / this.buckets()) % this.buckets();
  }

  /** Put both hash values of a key in the variables panel. */
  private showHomes(key: number): void {
    const n = this.buckets();
    this.t.set('h1', `${key} mod ${n} = ${this.home(0, key)}`);
    this.t.set('h2', `(${key} div ${n}) mod ${n} = ${this.home(1, key)}`);
  }

  /** Which table holds the key, or -1. Reads the key's two homes and nothing else. */
  private find(key: number): number {
    this.showHomes(key);
    for (let which = 0; which < 2; which++) {
      const bucket = this.home(which, key);
      this.tables[which].probe(bucket);
      if (this.tables[which].size(bucket) === 1 && this.tables[which].key(bucket, 0) === key) {
        return which;
      }
    }
    return -1;
  }

  contains(key: number): boolean {
    return this.find(key) !== -1;
  }

  /** Add a key. Returns false if it was already there. */
  add(key: number): boolean {
    if (this.find(key) !== -1) {
      return false;
    }
    const homeless = this.place(key);
    if (homeless !== -1) {
      this.rebuild(homeless);
    }
    this.count += 1;
    return true;
  }

  /**
   * Put a key in its home in the first table, pushing out whatever is there.
   *
   * The key pushed out goes to its home in the other table, and so on. Returns -1 once a
   * key lands in an empty bucket, or the key left without a bucket after MAX_MOVES placements.
   */
  private place(key: number): number {
    let carried = key;
    let which = 0;
    for (let move = 0; move < CuckooHashSet.MAX_MOVES; move++) {
      const table = this.tables[which];
      const bucket = this.home(which, carried);
      table.probe(bucket);
      if (table.size(bucket) === 0) {
        table.put(bucket, carried);
        return -1;
      }
      const evicted = table.key(bucket, 0);
      table.remove(bucket, 0);
      table.put(bucket, carried);
      carried = evicted;
      which = 1 - which;
      const name = which === 0 ? 'first' : 'second';
      this.t.note(`${carried} is pushed out and goes to its home in the ${name} table`);
      this.showHomes(carried);
    }
    return carried;
  }

  /** Double both tables and place every key again, until every key has a bucket. */
  private rebuild(homeless: number): void {
    const keys = [...this.toArray(), homeless];
    while (true) {
      this.t.note(
        `${CuckooHashSet.MAX_MOVES} placements and ${homeless} still has no bucket: ` +
          `grow both tables to ${2 * this.buckets()} buckets and place every key again`,
      );
      const size = 2 * this.buckets();
      this.tables[0].resize(size);
      this.tables[1].resize(size);
      homeless = -1;
      for (const key of keys) {
        this.showHomes(key);
        homeless = this.place(key);
        if (homeless !== -1) {
          break;
        }
      }
      if (homeless === -1) {
        return;
      }
    }
  }

  /** Remove a key. Returns false if it was not there. */
  remove(key: number): boolean {
    const which = this.find(key);
    if (which === -1) {
      return false;
    }
    this.tables[which].remove(this.home(which, key), 0);
    this.count -= 1;
    return true;
  }

  /** Every key: the first table bucket by bucket, then the second. Untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    for (const table of this.tables) {
      for (let bucket = 0; bucket < table.count(); bucket++) {
        if (table.size(bucket) === 1) {
          keys.push(table.peekKey(bucket, 0));
        }
      }
    }
    return keys;
  }
}

export function run(input: { buckets: number; operations: [string, number][] }, t: Tracer): void {
  const keys = new CuckooHashSet(t, input.buckets);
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
