// Segmented sieve: find the primes from low to high one block at a time, crossing out multiples of the primes up to √high.
import type { GridSpec, Tracer } from '#algoviz';

/** The largest r with r·r <= n, by Newton's method in whole numbers. No floating point, so no rounding error. */
function integerSquareRoot(n: number): number {
  if (n < 2) {
    return n;
  }
  let x = n;
  let y = Math.floor((x + 1) / 2);
  while (y < x) { // each step comes down towards √n and stops at the first estimate that does not decrease
    x = y;
    y = Math.floor((x + Math.floor(n / x)) / 2);
  }
  return x;
}

/** The numbers first..last in reading order, `width` to a row; 0 and 1, which are not prime, are left blank. */
function numberTable(first: number, last: number, width: number): GridSpec {
  const numbers: (number | null)[] = [];
  for (let k = first; k <= last; k++) {
    numbers.push(k >= 2 ? k : null);
  }
  const padding = (width - numbers.length % width) % width;
  for (let k = 0; k < padding; k++) {
    numbers.push(null);
  }
  const values: (number | null)[][] = [];
  for (let k = 0; k < numbers.length; k += width) {
    values.push(numbers.slice(k, k + width));
  }
  return { values };
}

/** The primes up to limit, by the ordinary sieve of Eratosthenes. */
function basePrimes(limit: number, t: Tracer): number[] {
  const shown = Math.max(limit, 1); // the table has at least one cell, for 1
  const base = t.grid('base', numberTable(1, shown, Math.min(shown, 10)));
  const crossedOut: boolean[] = new Array<boolean>(limit + 1).fill(false);
  const primes: number[] = [];
  for (let p = 2; p <= limit; p++) {
    if (crossedOut[p]) {
      continue;
    }
    primes.push(p);
    base.markCell(p - 1, 'done');
    for (let multiple = p * p; multiple <= limit; multiple += p) {
      crossedOut[multiple] = true;
      base.markCell(multiple - 1, 'rejected');
    }
  }
  return primes;
}

/** Return the primes from low to high, sieving `block` numbers at a time. 0 <= low <= high < 2^31. */
function segmentedSieve(low: number, high: number, block: number, t: Tracer): number[] {
  const limit = integerSquareRoot(high); // a composite up to high has a prime factor no larger than this
  t.set('√high', limit);
  const primes = basePrimes(limit, t);
  const segments = t.grid('segments', numberTable(low, high, block));
  const found: number[] = [];
  for (let lo = low; lo <= high; lo += block) {
    const hi = Math.min(lo + block - 1, high);
    t.enter('segment', { lo, hi });
    const crossedOut: boolean[] = new Array<boolean>(hi - lo + 1).fill(false); // memory for one block only
    for (const p of primes) {
      if (p * p > hi) {
        break; // this prime, and every later one, has no composite multiple to cross out here
      }
      const first = Math.max(p * p, Math.floor((lo + p - 1) / p) * p); // the first multiple of p in the block, but never p itself
      t.set('p', p);
      t.set('first multiple', first);
      for (let multiple = first; multiple <= hi; multiple += p) {
        crossedOut[multiple - lo] = true;
        segments.markCell(multiple - low, 'rejected');
      }
    }
    for (let k = lo; k <= hi; k++) {
      if (k >= 2 && !crossedOut[k - lo]) {
        found.push(k);
        segments.markCell(k - low, 'done');
      }
    }
    t.set('p', null);
    t.set('first multiple', null);
    t.exit();
  }
  t.note(`${found.length} primes from ${low} to ${high}, using ${primes.length} base primes and ${block} flags at a time`);
  return found;
}

interface Input {
  low: number;
  high: number;
  block: number;
}

export function run(input: Input, t: Tracer): void {
  segmentedSieve(input.low, input.high, input.block, t);
}
