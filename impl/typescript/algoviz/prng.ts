// SplitMix64, as specified in spec/trace-v1.md.
//
// Every language's tracer library implements exactly this generator so that randomized
// algorithms make the same choices everywhere. The 64-bit state is a bigint, because a
// JavaScript number holds only 53 bits exactly.

const MASK64 = (1n << 64n) - 1n;
const TWO_TO_MINUS_53 = 1.0 / 9007199254740992.0;

export class Prng {
  private state: bigint;

  /** A seed is any integer; it is taken modulo 2^64, as an unsigned number. */
  constructor(seed: number | bigint) {
    this.state = BigInt(seed) & MASK64;
  }

  /** The next 64 bits, as an unsigned bigint. */
  nextU64(): bigint {
    this.state = (this.state + 0x9e3779b97f4a7c15n) & MASK64;
    let z = this.state;
    z = ((z ^ (z >> 30n)) * 0xbf58476d1ce4e5b9n) & MASK64;
    z = ((z ^ (z >> 27n)) * 0x94d049bb133111ebn) & MASK64;
    return z ^ (z >> 31n);
  }

  /** Uniform-enough integer in [0, bound). */
  nextInt(bound: number): number {
    return Number(this.nextU64() % BigInt(bound));
  }

  /** A number in [0, 1). */
  nextDouble(): number {
    return Number(this.nextU64() >> 11n) * TWO_TO_MINUS_53;
  }

  /** Approximately standard normal: the sum of twelve uniform numbers, minus six. */
  nextGaussian(): number {
    let total = 0.0;
    for (let k = 0; k < 12; k++) {
      total += this.nextDouble();
    }
    return total - 6.0;
  }

  /** Shuffle in place: for i from n-1 down to 1, swap item i with a random item 0..i. */
  shuffle<T>(items: T[]): void {
    for (let i = items.length - 1; i > 0; i--) {
      const j = this.nextInt(i + 1);
      const held = items[i];
      items[i] = items[j];
      items[j] = held;
    }
  }
}
