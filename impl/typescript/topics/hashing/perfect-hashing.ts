// Perfect hashing (FKS): a static set of n keys in O(n) space with lookups that read two
// places. A first hash splits the keys into n buckets; a bucket of b keys gets its own table of
// b^2 slots and its own hash, drawn at random until no two of its keys collide.
import { Prng, type TracedBuckets, type TracedGrid, type Tracer } from '#algoviz';

const PRIME = 101; // keys must be smaller than this
const COLUMNS = ['keys', 'slots', 'a', 'b', 'tries'];

/** A member of the universal family: ((a * key + b) mod 101) mod size. */
function universal(a: number, b: number, key: number, size: number): number {
  return ((a * key + b) % PRIME) % size;
}

/** A set of distinct keys below 101, fixed when it is built. */
export class PerfectHashSet {
  private readonly t: Tracer;
  private readonly prng: Prng;
  private readonly first: TracedBuckets;
  private readonly a: number;
  private readonly b: number;
  private readonly params: TracedGrid;
  private readonly starts: number[] = []; // where each bucket's table begins in the second level
  private readonly sizes: number[] = [];
  private readonly second: TracedBuckets;

  constructor(t: Tracer, keys: number[], seed: number) {
    this.t = t;
    this.prng = new Prng(seed);
    const n = keys.length;
    this.first = t.buckets('first level', n);
    [this.a, this.b] = this.firstLevel(keys);
    this.params = t.table('second-level hashes', Array.from({ length: n }, (_, j) => String(j)), COLUMNS);
    const labels: string[] = [];
    for (let j = 0; j < n; j++) {
      const size = this.first.size(j) * this.first.size(j);
      this.starts.push(labels.length);
      this.sizes.push(size);
      for (let s = 0; s < size; s++) {
        labels.push(`${j}.${s}`);
      }
    }
    this.second = t.buckets('second level', labels.length, labels);
    for (let j = 0; j < n; j++) {
      this.secondLevel(j);
    }
  }

  /** A random member of the universal family: 1 <= a < 101, 0 <= b < 101. */
  private draw(): [number, number] {
    const a = 1 + this.prng.nextInt(PRIME - 1);
    const b = this.prng.nextInt(PRIME);
    return [a, b];
  }

  /** Hash every key into one of n chains, again until the squares of their lengths sum to at most 4n. */
  private firstLevel(keys: number[]): [number, number] {
    const n = keys.length;
    while (true) {
      const [a, b] = this.draw();
      this.t.set('h', `((${a}*x + ${b}) mod ${PRIME}) mod ${n}`);
      for (const key of keys) {
        this.first.put(universal(a, b, key, n), key);
      }
      let space = 0;
      for (let j = 0; j < n; j++) {
        space += this.first.size(j) * this.first.size(j);
      }
      this.t.set('second-level slots', `sum of squares = ${space}, at most ${4 * n}`);
      if (space <= 4 * n) {
        return [a, b];
      }
      this.t.note(`The buckets are too uneven: ${space} slots would be more than ${4 * n}. Draw another first hash`);
      this.first.resize(n);
    }
  }

  /** Give bucket j a table of b^2 slots and draw hashes until its keys land in different slots. */
  private secondLevel(j: number): void {
    const count = this.first.size(j);
    this.params.set(j, 0, count);
    this.params.set(j, 1, this.sizes[j]);
    if (count === 0) {
      return;
    }
    let tries = 0;
    while (true) {
      tries += 1;
      const [a, b] = this.draw();
      this.params.set(j, 2, a);
      this.params.set(j, 3, b);
      this.params.set(j, 4, tries);
      this.t.set('h', `((${a}*x + ${b}) mod ${PRIME}) mod ${this.sizes[j]}`);
      const placed: number[] = [];
      for (let i = 0; i < count; i++) {
        const key = this.first.key(j, i);
        const slot = this.starts[j] + universal(a, b, key, this.sizes[j]);
        this.second.probe(slot);
        if (this.second.size(slot) === 1) {
          this.t.note(`${key} collides with ${this.second.peekKey(slot, 0)} in slot ${j}.${slot - this.starts[j]}: empty this table and draw again`);
          for (const taken of placed) {
            this.second.remove(taken, 0);
          }
          break;
        }
        this.second.put(slot, key);
        placed.push(slot);
      }
      if (placed.length === count) {
        return;
      }
    }
  }

  /** Two reads: the key's row of parameters, then one slot of the second level. */
  contains(key: number): boolean {
    const n = this.first.count();
    const j = universal(this.a, this.b, key, n);
    this.t.set('h', `((${this.a}*${key} + ${this.b}) mod ${PRIME}) mod ${n} = ${j}`);
    if (this.sizes[j] === 0) {
      this.params.get(j, 1);
      this.t.note(`Bucket ${j} has no keys, so ${key} is not in the set`);
      return false;
    }
    const a = this.params.get(j, 2);
    const b = this.params.get(j, 3);
    const slot = universal(a, b, key, this.sizes[j]);
    this.t.set('h', `((${a}*${key} + ${b}) mod ${PRIME}) mod ${this.sizes[j]} = ${slot}`);
    const at = this.starts[j] + slot;
    this.second.probe(at);
    if (this.second.size(at) === 1 && this.second.key(at, 0) === key) {
      return true;
    }
    this.t.note(`${key} is not in the set: slot ${j}.${slot} is the only place it could be`);
    return false;
  }

  /** The size of the second level. */
  slots(): number {
    return this.second.count();
  }

  /** Every key in the second level, slot by slot, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    for (let s = 0; s < this.second.count(); s++) {
      if (this.second.size(s) === 1) {
        keys.push(this.second.peekKey(s, 0));
      }
    }
    return keys;
  }
}

export function run(input: { keys: number[]; seed: number; lookups: number[] }, t: Tracer): void {
  const keys = new PerfectHashSet(t, input.keys, input.seed);
  for (const key of input.lookups) {
    keys.contains(key);
  }
}
