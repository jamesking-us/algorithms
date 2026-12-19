// Sieve of Eratosthenes: find every prime up to n by crossing out the multiples of each prime.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** Return the primes up to n. The table shows 1..n in reading order, with 1 left blank. */
function sieveOfEratosthenes(numbers: TracedGrid, t: Tracer, n: number): number[] {
  const crossedOut: boolean[] = new Array<boolean>(n + 1).fill(false);
  const primes: number[] = [];
  for (let p = 2; p <= n; p++) {
    if (crossedOut[p]) {
      continue; // p is a multiple of a smaller prime
    }
    primes.push(p);
    t.set('p', p);
    numbers.markCell(p - 1, 'done'); // nothing smaller divides p: it is prime
    for (let multiple = p * p; multiple <= n; multiple += p) { // smaller multiples have a smaller prime factor
      crossedOut[multiple] = true;
      numbers.markCell(multiple - 1, 'rejected');
    }
  }
  return primes;
}

interface Input {
  numbers: GridSpec;
  n: number;
}

export function run(input: Input, t: Tracer): void {
  sieveOfEratosthenes(t.grid('numbers', input.numbers), t, input.n);
}
