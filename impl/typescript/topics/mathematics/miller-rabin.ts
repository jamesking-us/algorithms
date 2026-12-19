// The Miller-Rabin primality test: look for a base whose powers prove that n is composite.
import type { Tracer } from '#algoviz';

const BASES = [2, 3, 5, 7]; // no composite below 3,215,031,751 fools all four

/** a * b % m, exactly: a product of two remainders below 2^31 needs more digits than a double holds. */
function mulMod(a: number, b: number, m: number): number {
  return Number(BigInt(a) * BigInt(b) % BigInt(m));
}

/** base to the power exponent, modulo modulus, by repeated squaring. The modulus is from 2 to 2^31 - 1. */
function powerMod(base: number, exponent: number, modulus: number): number {
  let result = 1;
  let square = base % modulus;
  while (exponent > 0) {
    if (exponent % 2 === 1) {
      result = mulMod(result, square, modulus);
    }
    square = mulMod(square, square, modulus);
    exponent = Math.floor(exponent / 2);
  }
  return result;
}

/** Is n prime? n must be below 2^31, so that a product of two remainders fits in 64 bits. */
function isPrime(n: number, t: Tracer): boolean {
  if (n < 2) {
    t.note(`${n} is below 2, and the primes start at 2`);
    return false;
  }
  if (n % 2 === 0) {
    t.note(n === 2 ? '2 is the only even prime' : `${n} is even: 2 divides it`);
    return n === 2;
  }

  // Write n - 1 as d times a power of two, with d odd.
  let d = n - 1;
  let s = 0;
  t.set('d', d);
  t.set('s', s);
  while (d % 2 === 0) {
    d = Math.floor(d / 2);
    s += 1;
    t.set('d', d);
    t.set('s', s);
  }
  t.note(`${n} − 1 = ${d} × ${2 ** s}, and ${d} is odd`);

  const bases = BASES.filter((a) => a < n);
  const exponents = Array.from({ length: s }, (_, r) => String(d * 2 ** r)); // d, 2d, 4d, ... up to (n - 1) / 2
  const powers = t.table('powers', bases.map((a) => String(a)), exponents); // powers[a][e] = a^e mod n
  const witnesses = t.list('witnesses');
  for (let row = 0; row < bases.length; row++) {
    let x = powerMod(bases[row], d, n);
    powers.set(row, 0, x);
    let column = 0;
    let passed = x === 1 || x === n - 1;
    while (!passed && column < s - 1) {
      x = mulMod(x, x, n); // the next power in the row is the square of this one
      column += 1;
      powers.set(row, column, x);
      passed = x === n - 1;
    }
    if (passed) {
      powers.mark(row, column, 'done'); // a prime would do this too: the base says nothing against n
    } else {
      powers.mark(row, column, 'rejected'); // no prime leaves such a row: n is composite
      witnesses.append(bases[row]);
    }
  }

  const prime = witnesses.size() === 0;
  t.set('prime', prime ? 'yes' : 'no');
  if (prime) {
    t.note(`No base is a witness, and no composite below 3,215,031,751 fools all of 2, 3, 5 and 7: ${n} is prime`);
  } else {
    t.note(`One witness is proof enough: ${n} is composite`);
  }
  return prime;
}

interface Input {
  n: number;
}

export function run(input: Input, t: Tracer): void {
  isPrime(input.n, t);
}
