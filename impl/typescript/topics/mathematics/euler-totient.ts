// Euler's totient: φ(n) counts the numbers from 1 to n that share no factor with n. Found for one number from its
// prime factors, and for every number up to a limit by a sieve that applies the same formula to all of them at once.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

const PRIME = 0; // the columns of the factor table
const POWER = 1;
const PHI = 2;
const WIDTH = 10; // numbers per row of the sieve table, so that k sits in row k // 10, column k % 10

/** How many different primes divide n, so that the factor table has a row for each. */
function countPrimeFactors(n: number): number {
  let count = 0;
  let p = 2;
  while (p * p <= n) {
    if (n % p === 0) {
      count += 1;
      while (n % p === 0) {
        n = Math.floor(n / p);
      }
    }
    p += 1;
  }
  return count + (n > 1 ? 1 : 0);
}

/**
 * Return φ(n) from the prime factors of n, found by trial division: φ(n) = n · (1 - 1/p) for each prime p dividing n.
 *
 * n must be from 1 to 2^31 - 1.
 */
function totient(n: number, t: Tracer): number {
  const rows = countPrimeFactors(n);
  const table = t.table('factors of ' + String(n), ['start', ...Array.from({ length: rows }, (_, i) => String(i + 1))], ['p', 'power', 'φ']);
  let phi = n; // start from all n numbers, then strike out the multiples of each prime factor in turn
  table.set(0, PHI, phi);
  let row = 0;
  let rest = n; // what is left of n once the primes found so far are divided out
  let p = 2;
  while (p * p <= rest) { // a composite rest has a prime factor no larger than its square root
    if (rest % p === 0) {
      let power = 0;
      while (rest % p === 0) {
        rest = Math.floor(rest / p);
        power += 1;
      }
      phi = Math.floor(phi / p) * (p - 1); // one number in every p is a multiple of p: keep the other p - 1
      row += 1;
      table.set(row, PRIME, p);
      table.set(row, POWER, power);
      table.set(row, PHI, phi);
    }
    p += 1;
  }
  if (rest > 1) { // what is left has no factor up to its square root: it is a prime
    phi = Math.floor(phi / rest) * (rest - 1);
    row += 1;
    table.set(row, PRIME, rest);
    table.set(row, POWER, 1);
    table.set(row, PHI, phi);
  }
  table.mark(row, PHI, 'path');
  t.note(`φ(${n}) = ${phi}: that many numbers from 1 to ${n} share no factor with it`);
  return phi;
}

/** The numbers 0..n, ten to a row, as the starting values phi[k] = k; 0, which has no φ, is left blank. */
function sieveTable(n: number): GridSpec {
  const numbers: (number | null)[] = Array.from({ length: n + 1 }, (_, k) => (k >= 1 ? k : null));
  const padding = (WIDTH - numbers.length % WIDTH) % WIDTH;
  for (let k = 0; k < padding; k++) {
    numbers.push(null);
  }
  const values: (number | null)[][] = [];
  const rowLabels: string[] = [];
  for (let k = 0; k < numbers.length; k += WIDTH) {
    values.push(numbers.slice(k, k + WIDTH));
    rowLabels.push(String(k));
  }
  return {
    values,
    row_labels: rowLabels,
    col_labels: Array.from({ length: WIDTH }, (_, c) => '+' + String(c)),
  };
}

/** Turn phi[k] = k into φ(k) for every k up to n: each prime p multiplies all of its multiples by (1 - 1/p). */
function totientSieve(phi: TracedGrid, n: number, t: Tracer): void {
  for (let p = 2; p <= n; p++) {
    if (phi.get(phi.row(p), phi.col(p)) !== p) {
      continue; // a smaller prime has already changed it, so p is not prime
    }
    t.set('p', p);
    phi.markCell(p, 'done'); // untouched by every smaller prime: p is prime
    for (let multiple = p; multiple <= n; multiple += p) {
      const value = phi.get(phi.row(multiple), phi.col(multiple));
      phi.setCell(multiple, Math.floor(value / p) * (p - 1)); // exact: only smaller primes have divided it, so p still does
    }
  }
  t.set('p', null);
}

interface Input {
  number: number;
  n: number;
}

export function run(input: Input, t: Tracer): void {
  const number = input.number;
  totient(number, t);
  const n = input.n;
  const phi = t.grid('phi', sieveTable(n));
  t.note(`Now every number up to ${n} at once: phi[k] starts at k, found at row label + column label`);
  totientSieve(phi, n, t);
  if (number <= n) {
    phi.markCell(number, 'target');
    const value = phi.get(phi.row(number), phi.col(number));
    t.note(`The sieve agrees: phi[${number}] = ${value}`);
  }
}
