// What a hash set is for: asking "have I seen this value before?" without searching a list.
import type { TracedArray, TracedBuckets, TracedList, Tracer } from '#algoviz';

/** A set of non-negative integers: a hash table with separate chaining. */
export class IntHashSet {
  private readonly t: Tracer;
  private readonly table: TracedBuckets;
  private count = 0;

  constructor(t: Tracer, buckets: number) {
    this.t = t;
    this.table = t.buckets('set', buckets);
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

/** Copy the values of `a` to `result`, keeping only the first occurrence of each. */
function unique(a: TracedArray, seen: IntHashSet, result: TracedList<number>): void {
  for (let i = 0; i < a.size(); i++) {
    a.pointer('i', i);
    const value = a.get(i);
    if (seen.add(value)) {
      result.append(value);
      a.mark(i, 'path');
    } else {
      a.mark(i, 'rejected'); // seen before
    }
  }
  a.pointer('i', -1);
}

/** Put the values found in both `a` and `b` in `result`, each one once, in the order of `b`. */
function intersection(a: TracedArray, b: TracedArray, seen: IntHashSet, result: TracedList<number>): void {
  for (let i = 0; i < a.size(); i++) {
    a.pointer('i', i);
    const value = a.get(i);
    seen.add(value);
  }
  a.pointer('i', -1);
  for (let j = 0; j < b.size(); j++) {
    b.pointer('j', j);
    const value = b.get(j);
    if (seen.remove(value)) { // taken out, so a repeat in b is not reported again
      result.append(value);
      b.mark(j, 'path');
    } else {
      b.mark(j, 'rejected');
    }
  }
  b.pointer('j', -1);
}

export function run(input: { task: string; buckets: number; a: number[]; b: number[] }, t: Tracer): void {
  const a = t.array('a', input.a);
  if (input.task === 'unique') {
    const seen = new IntHashSet(t, input.buckets);
    unique(a, seen, t.list('result'));
  } else if (input.task === 'intersection') {
    const b = t.array('b', input.b);
    const seen = new IntHashSet(t, input.buckets);
    intersection(a, b, seen, t.list('result'));
  }
}
