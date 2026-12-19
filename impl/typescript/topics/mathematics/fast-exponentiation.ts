// Fast exponentiation: raise a number to a large power, modulo m, by squaring instead of multiplying one at a time.
import type { Tracer } from '#algoviz';

/** The bits of n as they are written in binary: the most significant first. */
function binaryDigits(n: number): number[] {
  const digits = [n % 2];
  n = Math.floor(n / 2);
  while (n > 0) {
    digits.push(n % 2);
    n = Math.floor(n / 2);
  }
  digits.reverse();
  return digits;
}

/** a * b % m without losing digits: the product of two numbers below 2^31 needs more than a double holds. */
function mulMod(a: number, b: number, m: number): number {
  return Number(BigInt(a) * BigInt(b) % BigInt(m));
}

/** Return base to the power exponent, modulo modulus. The modulus must be below 2^31. */
function powerMod(base: number, exponent: number, modulus: number, t: Tracer): number {
  const bits = t.array('bits', binaryDigits(exponent));
  let result = 1 % modulus;
  let square = base % modulus; // the base to the power 1, then 2, 4, 8, ...: squared once for each bit
  let multiplications = 0;
  t.set('result', result);
  t.set('square', square);
  for (let i = bits.size() - 1; i >= 0; i--) { // from the least significant bit
    bits.range('bits left', 0, i);
    if (bits.get(i) === 1) {
      result = mulMod(result, square, modulus); // this power of two is part of the exponent
      multiplications += 1;
      bits.mark(i, 'path');
      t.set('result', result);
    }
    if (i > 0) { // after the last bit, another square would never be used
      square = mulMod(square, square, modulus);
      multiplications += 1;
      t.set('square', square);
    }
  }
  bits.range('bits left', 0, -1);
  t.set('multiplications', multiplications);
  t.note(`Multiplying by the base one step at a time would take ${Math.max(exponent - 1, 0)} multiplications`);
  return result;
}

interface Input {
  base: number;
  exponent: number;
  modulus: number;
}

export function run(input: Input, t: Tracer): void {
  powerMod(input.base, input.exponent, input.modulus, t);
}
