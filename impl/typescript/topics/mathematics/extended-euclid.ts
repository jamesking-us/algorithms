// Extended Euclid: the greatest common divisor of a and b, and whole numbers x and y with a·x + b·y equal to it.
import type { Tracer } from '#algoviz';

const Q = 0; // the columns of the table
const R = 1;
const X = 2;
const Y = 3;

/**
 * Return (g, x, y) where g is the greatest common divisor of a and b, and a·x + b·y = g.
 *
 * Neither number may be negative, and both must be below 2^30.
 */
function extendedGcd(a: number, b: number, t: Tracer): [number, number, number] {
  const rows = countDivisions(a, b) + 2;
  const table = t.table('table', Array.from({ length: rows }, (_, i) => String(i)), ['q', 'r', 'x', 'y']);
  // Every row keeps r = a·x + b·y true. The first two rows say so for a and b themselves.
  let oldR = a;
  let oldX = 1;
  let oldY = 0;
  table.set(0, R, oldR);
  table.set(0, X, oldX);
  table.set(0, Y, oldY);
  let r = b;
  let x = 0;
  let y = 1;
  table.set(1, R, r);
  table.set(1, X, x);
  table.set(1, Y, y);

  let i = 1; // the row that holds r, x and y
  while (r !== 0) {
    const q = Math.floor(oldR / r);
    // The next row is the row before, minus q times this row. The equation stays true.
    [oldR, r] = [r, oldR - q * r];
    [oldX, x] = [x, oldX - q * x];
    [oldY, y] = [y, oldY - q * y];
    i += 1;
    table.set(i, Q, q);
    table.set(i, R, r);
    table.set(i, X, x);
    table.set(i, Y, y);
  }

  // The last row whose remainder is not zero holds the answer.
  table.mark(i - 1, R, 'path');
  table.mark(i - 1, X, 'path');
  table.mark(i - 1, Y, 'path');
  t.note(`${a} × ${oldX} + ${b} × ${oldY} = ${oldR}`);
  return [oldR, oldX, oldY];
}

/** Return the number below modulus that gives 1 when multiplied by a, modulo modulus, or null if there is none. */
function modularInverse(a: number, modulus: number, t: Tracer): number | null {
  const [g, , y] = extendedGcd(modulus, a, t);
  if (g !== 1) {
    t.note(`${a} and ${modulus} share the factor ${g}, so ${a} has no inverse modulo ${modulus}`);
    return null;
  }
  // modulus·x + a·y = 1, and modulo the modulus the first term vanishes: a·y = 1.
  const inverse = ((y % modulus) + modulus) % modulus; // y may be negative: bring it into the range 0 to modulus - 1
  t.set('inverse', inverse);
  t.note(`${a} × ${inverse} leaves 1 when divided by ${modulus}: ${inverse} is the inverse of ${a} modulo ${modulus}`);
  return inverse;
}

/** How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each. */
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
  b?: number;
  modulus?: number;
}

export function run(input: Input, t: Tracer): void {
  if (input.modulus !== undefined) {
    modularInverse(input.a, input.modulus, t);
  } else {
    extendedGcd(input.a, input.b!, t);
  }
}
