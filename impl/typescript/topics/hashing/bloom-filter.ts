// A Bloom filter: a few bits per key answer "was this key added?" with "definitely not"
// or "probably yes", without storing the keys.
import type { TracedArray, Tracer } from '#algoviz';

const MULTIPLIERS = [31, 37, 41]; // one hash function for each multiplier

/** A number computed from every letter of the word. Each multiplier gives a different function. */
export function hashOf(word: string, multiplier: number): number {
  let h = 0;
  for (const letter of word) {
    h = (h * multiplier + letter.codePointAt(0)!) & 0x7fffffff; // keep 31 bits: the same in every language
  }
  return h;
}

/** A set of words that can be added to and asked about, but never listed or removed from. */
export class BloomFilter {
  private readonly t: Tracer;
  private readonly bits: TracedArray;

  constructor(t: Tracer, size: number) {
    this.t = t;
    this.bits = t.array('bits', new Array<number>(size).fill(0));
  }

  /** The three bits that belong to a word: one from each hash function. */
  positions(word: string): number[] {
    return MULTIPLIERS.map((multiplier) => hashOf(word, multiplier) % this.bits.size());
  }

  /** Hash the word three ways and point at its three bits. */
  private locate(word: string): number[] {
    const positions = this.positions(word);
    this.t.set('hash', `${word}: bits ${positions[0]}, ${positions[1]}, ${positions[2]}`);
    for (let k = 0; k < positions.length; k++) {
      this.bits.pointer(`h${k + 1}`, positions[k]);
    }
    return positions;
  }

  /** Set the word's three bits. */
  add(word: string): void {
    for (const position of this.locate(word)) {
      this.bits.set(position, 1);
    }
  }

  /** false means the word was never added. true means it probably was. */
  mightContain(word: string): boolean {
    for (const position of this.locate(word)) {
      if (this.bits.get(position) === 0) {
        this.t.note(`${word}: definitely not added, because bit ${position} is 0`);
        return false;
      }
    }
    this.t.note(`${word}: probably added, because all three bits are 1`);
    return true;
  }

  /** The bits, untraced. */
  toArray(): number[] {
    return this.bits.toArray();
  }
}

export function run(input: { bits: number; operations: [string, string][] }, t: Tracer): void {
  const words = new BloomFilter(t, input.bits);
  for (const [name, word] of input.operations) {
    if (name === 'add') {
      words.add(word);
    } else if (name === 'query') {
      words.mightContain(word);
    }
  }
}
