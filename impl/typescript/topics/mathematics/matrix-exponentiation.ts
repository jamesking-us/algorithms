// Matrix exponentiation: the nth Fibonacci number from the nth power of a 2 × 2 matrix, found by repeated squaring.
import type { TracedGrid, Tracer } from '#algoviz';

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

/**
 * Write a × b into product, which may be a or b itself: every entry is worked out before any is written.
 *
 * With a modulus of 0 nothing is reduced, and the entries must stay below 2^31.
 */
function multiply(a: TracedGrid, b: TracedGrid, product: TracedGrid, modulus: number): void {
  const entries = [[0, 0], [0, 0]];
  for (let i = 0; i < 2; i++) {
    for (let j = 0; j < 2; j++) {
      // A sum of two products of remainders can need more digits than a double holds: add them up exactly.
      let total = 0n;
      for (let k = 0; k < 2; k++) { // row i of a times column j of b
        const left = a.get(i, k);
        const right = b.get(k, j);
        total += BigInt(left) * BigInt(right);
      }
      entries[i][j] = Number(modulus > 0 ? total % BigInt(modulus) : total);
    }
  }
  for (let i = 0; i < 2; i++) {
    for (let j = 0; j < 2; j++) {
      product.set(i, j, entries[i][j]);
    }
  }
}

/**
 * Return the nth Fibonacci number, modulo modulus unless it is 0. Without a modulus n must be at most 45.
 *
 * [[1, 1], [1, 0]] to the power n is [[F(n + 1), F(n)], [F(n), F(n - 1)]]: each multiplication by the matrix
 * moves the pair (F(k + 1), F(k)) one step along.
 */
function fibonacci(n: number, modulus: number, t: Tracer): number {
  const labels = ['0', '1'];
  const result = t.table('result', labels, labels);
  for (let i = 0; i < 2; i++) {
    for (let j = 0; j < 2; j++) {
      result.set(i, j, i === j ? 1 : 0); // the identity: the matrix to the power 0
    }
  }
  const power = t.table('power', labels, labels);
  for (let i = 0; i < 2; i++) {
    for (let j = 0; j < 2; j++) {
      power.set(i, j, i === 1 && j === 1 ? 0 : 1); // the matrix to the power 1, then 2, 4, 8, ...
    }
  }
  const digits = binaryDigits(n);
  const places = Array.from({ length: digits.length }, (_, i) => String(digits.length - 1 - i)); // the bit under k is worth 2^k
  const bits = t.grid('bits of n', { values: [digits], row_labels: ['n'], col_labels: places });
  for (let i = digits.length - 1; i >= 0; i--) { // from the least significant bit
    if (bits.get(0, i) === 1) {
      multiply(result, power, result, modulus); // this power of two is part of n
      bits.mark(0, i, 'path');
    }
    if (i > 0) { // after the last bit, another square would never be used
      multiply(power, power, power, modulus);
      t.set('power of the matrix', 2 ** (digits.length - i));
    }
  }
  const answer = result.get(0, 1);
  result.mark(0, 1, 'path');
  t.set('F(n)', answer);
  if (modulus > 0) {
    t.note(`F(${n}) leaves ${answer} when divided by ${modulus}`);
  } else {
    t.note(`F(${n}) = ${answer}`);
  }
  return answer;
}

interface Input {
  n: number;
  modulus?: number;
}

export function run(input: Input, t: Tracer): void {
  fibonacci(input.n, input.modulus ?? 0, t);
}
