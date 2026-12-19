// HyperLogLog: estimate how many different items a stream holds from a few small registers,
// each remembering the longest run of leading zeros seen among the hashes sent to it.
import { fmath, type TracedArray, type Tracer } from '#algoviz';

const HASH_BITS = 16; // every item is hashed to this many bits

/**
 * A 16-bit hash of a non-negative integer, scrambled so that every bit looks like a coin toss.
 * `>>> 0` reads a result as an unsigned 32-bit number, and `Math.imul` multiplies modulo 2^32.
 */
export function hashOf(item: number): number {
  let h = (item + 0x9e3779b9) >>> 0; // keep 32 bits: the same in every language
  h = (h ^ (h >>> 16)) >>> 0;
  h = Math.imul(h, 0x85ebca6b) >>> 0;
  h = (h ^ (h >>> 13)) >>> 0;
  h = Math.imul(h, 0xc2b2ae35) >>> 0;
  h = (h ^ (h >>> 16)) >>> 0;
  return h >>> 16; // the top 16 of the 32 bits
}

/** A number written in binary with exactly `width` digits. */
function bits(value: number, width: number): string {
  let text = '';
  for (let k = width - 1; k >= 0; k--) {
    text += ((value >> k) & 1) === 1 ? '1' : '0';
  }
  return text;
}

/** The constant that corrects the bias of the harmonic mean for m registers. */
function alpha(m: number): number {
  if (m === 16) {
    return 0.673;
  }
  if (m === 32) {
    return 0.697;
  }
  if (m === 64) {
    return 0.709;
  }
  return 0.7213 / (1.0 + 1.079 / m);
}

/** A counter of distinct items with 2^indexBits registers, for indexBits from 4 to 8. */
export class HyperLogLog {
  private readonly t: Tracer;
  private readonly indexBits: number;
  private readonly restBits: number;
  private readonly registers: TracedArray;

  constructor(t: Tracer, indexBits: number) {
    this.t = t;
    this.indexBits = indexBits;
    this.restBits = HASH_BITS - indexBits;
    this.registers = t.array('registers', new Array<number>(1 << indexBits).fill(0));
  }

  /** Which register an item is sent to: the first indexBits bits of its hash. */
  registerOf(item: number): number {
    return hashOf(item) >> this.restBits;
  }

  /**
   * Where the first 1 is among the remaining bits of the hash, counting from 1.
   *
   * A hash whose remaining bits are all 0 gets one more than their number.
   */
  rankOf(item: number): number {
    const rest = hashOf(item) & ((1 << this.restBits) - 1);
    let rank = 1;
    let probe = 1 << (this.restBits - 1);
    while (probe > 0 && (rest & probe) === 0) {
      rank += 1;
      probe >>= 1;
    }
    return rank;
  }

  /** Whether adding the item would change a register. Untraced. */
  raises(item: number): boolean {
    return this.rankOf(item) > this.registers.peek(this.registerOf(item));
  }

  /** Take one item of the stream into account. */
  add(item: number): void {
    const h = hashOf(item);
    const register = this.registerOf(item);
    const rank = this.rankOf(item);
    const rest = h & ((1 << this.restBits) - 1);
    this.t.set('hash', `${item}: ${bits(register, this.indexBits)} | ${bits(rest, this.restBits)}`);
    this.registers.pointer('register', register);
    this.t.set('rank', rank);
    if (rank > this.registers.get(register)) {
      this.registers.set(register, rank); // a register keeps the largest rank it has seen
    }
  }

  /** About how many different items have been added. */
  estimate(): number {
    const m = this.registers.size();
    let total = 0.0; // the sum of 2^-register over all registers
    let zeros = 0;
    for (let j = 0; j < m; j++) {
      const value = this.registers.peek(j);
      total += 1.0 / (1 << value);
      if (value === 0) {
        zeros += 1;
      }
    }
    const raw = Math.trunc((alpha(m) * m * m) / total);
    this.t.set('zero registers', zeros);
    this.t.set('raw estimate', raw);
    let estimate = raw;
    if (raw <= Math.floor((5 * m) / 2) && zeros > 0) {
      // Few items and registers still untouched: counting the untouched ones is more accurate.
      estimate = Math.trunc(m * fmath.log(m / zeros));
      this.t.note(
        `The raw estimate ${raw} is small and ${zeros} of the ${m} registers are still zero: ` +
          `use ${m} × ln(${m}/${zeros}) instead`,
      );
    }
    this.t.set('estimate', estimate);
    return estimate;
  }

  /** The registers, untraced. */
  toArray(): number[] {
    return this.registers.toArray();
  }
}

export function run(input: { index_bits: number; shown: number; streams: number[][] }, t: Tracer): void {
  const counter = new HyperLogLog(t, input.index_bits);
  const shown = input.shown; // this many items are shown in full; after that, only those that raise a register
  const seen = new Set<number>(); // the exact answer, which costs the memory the registers save
  let added = 0;
  for (const stream of input.streams) {
    for (const item of stream) {
      if (added === shown) {
        t.note('From here on, only the items that raise a register are shown');
      }
      const quiet = added >= shown && !counter.raises(item);
      if (quiet) {
        t.pause();
      }
      counter.add(item);
      if (quiet) {
        t.resume();
      }
      seen.add(item);
      added += 1;
    }
    const estimate = counter.estimate();
    t.note(`After ${added} items the estimate is ${estimate} distinct items. The true count is ${seen.size}`);
  }
}
