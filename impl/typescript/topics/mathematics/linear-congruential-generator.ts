// Linear congruential generator: pseudo-random numbers from one multiplication, one addition and one remainder.
import type { Tracer } from '#algoviz';

/** The whole generator: each number is computed from the one before it and from nothing else. */
function nextState(state: number, multiplier: number, increment: number, modulus: number): number {
  // The product of two numbers below 2^31 needs more digits than a double holds: compute it exactly.
  return Number((BigInt(multiplier) * BigInt(state) + BigInt(increment)) % BigInt(modulus));
}

/**
 * Generate `count` numbers after the seed, watching for the first one that comes back.
 *
 * Return (lead, period): how many numbers come before the cycle and how long the cycle is,
 * or null if no number came back. The seed must be below the modulus, and the modulus below 2^31.
 */
function generate(
  multiplier: number, increment: number, modulus: number, seed: number, count: number, t: Tracer,
): [number, number] | null {
  const sequence = t.array('sequence', [seed, ...new Array<number>(count).fill(0)]);
  const firstSeen: number[] = new Array<number>(modulus).fill(-1); // firstSeen[x]: the position where x first appeared
  firstSeen[seed] = 0;
  let lead = 0;
  let period = 0; // the period stays 0 until a number comes back
  let state = seed;
  for (let i = 1; i <= count; i++) {
    state = nextState(state, multiplier, increment, modulus);
    sequence.set(i, state);
    if (period > 0) {
      sequence.range('repeat', lead + period, i);
    } else if (firstSeen[state] < 0) {
      firstSeen[state] = i;
      sequence.range('generated', 0, i);
    } else {
      // The same number again. The next one depends only on this one, so everything repeats.
      lead = firstSeen[state];
      period = i - lead;
      sequence.mark(lead, 'active');
      sequence.mark(i, 'active');
      sequence.range('generated', 0, -1);
      if (lead > 0) {
        sequence.range('lead-in', 0, lead - 1);
      }
      sequence.range('cycle', lead, i - 1);
      sequence.range('repeat', i, i);
      t.set('period', period);
    }
  }
  return period > 0 ? [lead, period] : null;
}

interface Input {
  multiplier: number;
  increment: number;
  modulus: number;
  seed: number;
  count: number;
}

export function run(input: Input, t: Tracer): void {
  generate(input.multiplier, input.increment, input.modulus, input.seed, input.count, t);
}
