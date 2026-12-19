// Euclid's algorithm: the greatest common divisor of two numbers, by taking remainders.
import type { Tracer } from '#algoviz';

/** Return the largest number that divides both a and b. Neither may be negative. */
function gcd(a: number, b: number, t: Tracer): number {
  // The picture: a, then b, then every remainder. Each is the remainder of the two before it.
  const remainders = t.array('remainders', [a, b, ...new Array<number>(countDivisions(a, b)).fill(0)]);
  let i = 1; // remainders[i - 1] is a and remainders[i] is b
  remainders.range('current pair', i - 1, i);
  t.set('a', a);
  t.set('b', b);
  while (b !== 0) {
    [a, b] = [b, a % b]; // whatever divides both a and b divides a % b too, and the other way round
    i += 1;
    remainders.set(i, b);
    remainders.range('current pair', i - 1, i);
    t.set('a', a);
    t.set('b', b);
  }
  remainders.range('current pair', 0, -1);
  remainders.mark(i - 1, 'path'); // the last remainder that is not zero
  t.set('gcd', a);
  return a;
}

/** How many divisions the algorithm makes for a and b, so that the picture has a place for each remainder. */
function countDivisions(a: number, b: number): number {
  let count = 0;
  while (b !== 0) {
    [a, b] = [b, a % b];
    count += 1;
  }
  return count;
}

interface Input {
  a: number;
  b: number;
}

export function run(input: Input, t: Tracer): void {
  gcd(input.a, input.b, t);
}
