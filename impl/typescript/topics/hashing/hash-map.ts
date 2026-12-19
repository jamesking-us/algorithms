// A hash map with separate chaining, used to count how often each word of a text occurs.
import type { TracedBuckets, Tracer } from '#algoviz';

/** A number computed from every letter of the word, in order. */
export function hashOf(word: string): number {
  let h = 0;
  for (const letter of word) {
    h = (h * 31 + letter.codePointAt(0)!) & 0x7fffffff; // keep 31 bits: the same in every language
  }
  return h;
}

/**
 * A map from words to counts.
 *
 * An entry stores the word's hash code as its key and the count as its value. The word
 * itself is only the label shown on screen, so entries are compared by hash code.
 */
export class ChainedHashMap {
  private readonly t: Tracer;
  private readonly table: TracedBuckets;
  private count = 0;

  constructor(t: Tracer, buckets: number) {
    this.t = t;
    this.table = t.buckets('table', buckets);
  }

  /** Reduce the hash code to a bucket number and go to that bucket. */
  private findBucket(word: string, code: number): number {
    const bucket = code % this.table.count();
    this.t.set('hash', `${word}: ${code} mod ${this.table.count()} = ${bucket}`);
    this.table.probe(bucket);
    return bucket;
  }

  /** Where the entry with this hash code is in the bucket's chain, or -1. */
  private position(bucket: number, code: number): number {
    for (let i = 0; i < this.table.size(bucket); i++) {
      if (this.table.key(bucket, i) === code) {
        return i;
      }
    }
    return -1;
  }

  /** The count stored for a word, or null if the word has no entry. */
  get(word: string): number | null {
    const code = hashOf(word);
    const bucket = this.findBucket(word, code);
    const i = this.position(bucket, code);
    if (i === -1) {
      this.t.note(`No entry for ${word}`);
      return null;
    }
    return this.table.value(bucket, i);
  }

  /** Add one to a word's count, starting a new entry at 1. Returns the new count. */
  increment(word: string): number {
    const code = hashOf(word);
    const bucket = this.findBucket(word, code);
    const i = this.position(bucket, code);
    if (i === -1) {
      this.table.put(bucket, code, 1, word);
      this.count += 1;
      return 1;
    }
    const value = this.table.value(bucket, i)! + 1;
    this.table.setValue(bucket, i, value);
    return value;
  }

  /** Every [hash code, count] pair, bucket by bucket, untraced. */
  toArray(): [number, number | null][] {
    const items: [number, number | null][] = [];
    for (let bucket = 0; bucket < this.table.count(); bucket++) {
      for (let i = 0; i < this.table.size(bucket); i++) {
        items.push([this.table.peekKey(bucket, i), this.table.value(bucket, i)]);
      }
    }
    return items;
  }
}

export function run(input: { buckets: number; text: string; lookups: string[] }, t: Tracer): void {
  const counts = new ChainedHashMap(t, input.buckets);
  for (const word of input.text.split(/\s+/).filter((w) => w !== '')) {
    counts.increment(word);
  }
  for (const word of input.lookups) {
    counts.get(word);
  }
}
