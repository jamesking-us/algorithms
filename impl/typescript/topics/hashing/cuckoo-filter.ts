// A cuckoo filter: a few bits per word answer "was this word added?" with "definitely not"
// or "probably yes". It keeps a short fingerprint of each word in one of two buckets, and unlike
// a Bloom filter it can remove a word again.
import { Prng, type TracedBuckets, type Tracer } from '#algoviz';

const FINGERPRINTS = 15; // fingerprints run from 1 to 15: four bits, with 0 kept for "empty"
const MAX_KICKS = 8; // fingerprints one insert may push out before the filter counts as full

/** A number computed from every letter of the word. Each multiplier gives a different function. */
export function hashOf(word: string, multiplier: number): number {
  let h = 0;
  for (const letter of word) {
    h = (h * multiplier + letter.codePointAt(0)!) & 0x7fffffff; // keep 31 bits: the same in every language
  }
  return h;
}

/** A hash of the fingerprint alone, so that either bucket can be found from the other. */
function fingerprintHash(fingerprint: number): number {
  return Math.floor(((fingerprint * 2654435761) % 4294967296) / 65536);
}

/**
 * A multiset of words stored as fingerprints in buckets of `slots` entries each.
 *
 * The number of buckets must be a power of two, at least 2, so that `i xor offset(f)` always
 * names another bucket and applying it twice leads back to `i`.
 */
export class CuckooFilter {
  private readonly t: Tracer;
  private readonly slots: number;
  private readonly prng: Prng;
  private readonly table: TracedBuckets;
  private stash = 0; // a fingerprint with no bucket after a failed insert; 0 when there is none
  private stashBucket = 0;

  constructor(t: Tracer, buckets: number, slots: number, seed: number) {
    this.t = t;
    this.slots = slots;
    this.prng = new Prng(seed);
    this.table = t.buckets('filter', buckets);
  }

  fingerprint(word: string): number {
    return (hashOf(word, 37) % FINGERPRINTS) + 1;
  }

  firstBucket(word: string): number {
    return hashOf(word, 31) % this.table.count();
  }

  /** What to xor a bucket number with to reach the other bucket: from 1 to buckets - 1, never 0. */
  offset(fingerprint: number): number {
    return 1 + (fingerprintHash(fingerprint) % (this.table.count() - 1));
  }

  /** The fingerprint's other bucket, worked out from this one and the fingerprint alone. */
  otherBucket(bucket: number, fingerprint: number): number {
    return bucket ^ this.offset(fingerprint);
  }

  /** The word's fingerprint and its two buckets, shown in the variables panel. */
  private locate(word: string): [number, number, number] {
    const fingerprint = this.fingerprint(word);
    const first = this.firstBucket(word);
    const second = this.otherBucket(first, fingerprint);
    this.t.set('fingerprint', `${word}: ${fingerprint}`);
    this.t.set('buckets', `i1 = ${first}, i2 = ${first} xor ${this.offset(fingerprint)} = ${second}`);
    return [fingerprint, first, second];
  }

  /** Where the fingerprint is in the bucket, or -1. */
  private find(bucket: number, fingerprint: number): number {
    this.table.probe(bucket);
    for (let i = 0; i < this.table.size(bucket); i++) {
      if (this.table.key(bucket, i) === fingerprint) {
        return i;
      }
    }
    return -1;
  }

  /** Store the word's fingerprint. Returns false if the filter is already full. */
  add(word: string): boolean {
    if (this.stash !== 0) {
      this.t.note('The filter is full: a fingerprint is already waiting in the stash');
      return false;
    }
    let [fingerprint, first, second] = this.locate(word);
    for (const bucket of [first, second]) {
      this.table.probe(bucket);
      if (this.table.size(bucket) < this.slots) {
        this.table.put(bucket, fingerprint);
        return true;
      }
    }
    // Both buckets are full: push a fingerprint out and send it to its other bucket.
    let bucket = this.prng.nextInt(2) === 0 ? first : second;
    for (let kick = 0; kick < MAX_KICKS; kick++) {
      const victimSlot = this.prng.nextInt(this.slots);
      const victim = this.table.key(bucket, victimSlot);
      this.table.remove(bucket, victimSlot);
      this.table.put(bucket, fingerprint);
      fingerprint = victim;
      bucket = this.otherBucket(bucket, fingerprint);
      this.t.note(`Fingerprint ${fingerprint} is pushed out and goes to its other bucket, ${bucket}`);
      this.table.probe(bucket);
      if (this.table.size(bucket) < this.slots) {
        this.table.put(bucket, fingerprint);
        return true;
      }
    }
    this.t.note(`${MAX_KICKS} fingerprints moved and ${fingerprint} still has no room: keep it in the stash`);
    this.stash = fingerprint;
    this.stashBucket = bucket;
    this.t.set('stash', `${fingerprint} (bucket ${bucket})`);
    return true;
  }

  private inStash(fingerprint: number, first: number, second: number): boolean {
    return this.stash === fingerprint && (this.stashBucket === first || this.stashBucket === second);
  }

  /** false means the word was never added. true means it probably was. */
  mightContain(word: string): boolean {
    const [fingerprint, first, second] = this.locate(word);
    if (this.find(first, fingerprint) !== -1 || this.find(second, fingerprint) !== -1) {
      this.t.note(`${word}: probably added, because fingerprint ${fingerprint} is in one of its buckets`);
      return true;
    }
    if (this.inStash(fingerprint, first, second)) {
      this.t.note(`${word}: probably added, because fingerprint ${fingerprint} is in the stash`);
      return true;
    }
    this.t.note(`${word}: definitely not added, because neither bucket holds fingerprint ${fingerprint}`);
    return false;
  }

  /** Remove one copy of the word's fingerprint. Only remove words that were added. */
  remove(word: string): boolean {
    const [fingerprint, first, second] = this.locate(word);
    for (const bucket of [first, second]) {
      const i = this.find(bucket, fingerprint);
      if (i !== -1) {
        this.table.remove(bucket, i);
        return true;
      }
    }
    if (this.inStash(fingerprint, first, second)) {
      this.stash = 0;
      this.t.set('stash', null);
      return true;
    }
    return false;
  }

  /** The fingerprints in each bucket, untraced. */
  fingerprints(): number[][] {
    return Array.from({ length: this.table.count() }, (_, b) =>
      Array.from({ length: this.table.size(b) }, (_, i) => this.table.peekKey(b, i)),
    );
  }
}

interface Input {
  buckets: number;
  slots: number;
  seed: number;
  operations: [string, string][];
}

export function run(input: Input, t: Tracer): void {
  const words = new CuckooFilter(t, input.buckets, input.slots, input.seed);
  for (const [name, word] of input.operations) {
    if (name === 'add') {
      words.add(word);
    } else if (name === 'query') {
      words.mightContain(word);
    } else if (name === 'remove') {
      words.remove(word);
    }
  }
}
