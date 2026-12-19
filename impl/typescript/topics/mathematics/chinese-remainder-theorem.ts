// Chinese remainder theorem: find x from its remainders, combining the congruences x ≡ a (mod m) two at a time.
import type { Tracer } from '#algoviz';

const A = 0; // the columns of the congruence table
const M = 1;
const CHECK = 2;
const X = 0; // the columns of the table of combined congruences
const MODULUS = 1;
const GCD = 2;
const INVERSE = 3;
const K = 4;

/** Return (g, x, y) with g the greatest common divisor of a and b, and a·x + b·y = g (its own topic: Extended Euclid). */
function extendedGcd(a: number, b: number): [number, number, number] {
  let oldR = a;
  let r = b;
  let oldX = 1;
  let x = 0;
  let oldY = 0;
  let y = 1;
  while (r !== 0) {
    const q = Math.floor(oldR / r);
    [oldR, r] = [r, oldR - q * r];
    [oldX, x] = [x, oldX - q * x];
    [oldY, y] = [y, oldY - q * y];
  }
  return [oldR, oldX, oldY];
}

/** The remainder of a divided by m, from 0 to m - 1 even when a is negative. */
function floorMod(a: number, m: number): number {
  return ((a % m) + m) % m;
}

/**
 * Return (x, M): every number ≡ x (mod M) satisfies all the congruences x ≡ a (mod m), or null if none does.
 *
 * Each pair is [a, m] with 0 <= a < m. The least common multiple of the moduli must be below 2^31.
 */
function chineseRemainder(congruences: number[][], t: Tracer): [number, number] | null {
  const count = congruences.length;
  const table = t.table('congruences', Array.from({ length: count }, (_, i) => String(i + 1)), ['a', 'm', 'x mod m']);
  congruences.forEach(([a, m], i) => {
    table.set(i, A, a);
    table.set(i, M, m);
  });
  const stepLabels = ['1', ...Array.from({ length: count - 1 }, (_, i) => `1 to ${i + 2}`)];
  const steps = t.table('combined', stepLabels, ['x', 'M', 'g', 'inverse', 'k']);
  let x = table.get(0, A); // the first congruence on its own: x ≡ a (mod m)
  let modulus = table.get(0, M);
  steps.set(0, X, x);
  steps.set(0, MODULUS, modulus);
  for (let i = 1; i < count; i++) {
    const a = table.get(i, A);
    const m = table.get(i, M);
    // Every solution so far is x + modulus·k. Find the k with x + modulus·k ≡ a (mod m), i.e. modulus·k ≡ a − x.
    const [g, u] = extendedGcd(modulus, m); // modulus·u + m·v = g
    steps.set(i, GCD, g);
    const difference = a - x;
    if (difference % g !== 0) {
      // modulus·k − (a − x) is a multiple of m, so g, which divides both modulus and m, must divide a − x.
      steps.mark(i, GCD, 'rejected');
      t.note(`${g} divides both moduli but not ${a} − ${x} = ${difference}: no number satisfies them all`);
      return null;
    }
    const step = Math.floor(m / g); // k only matters modulo m / g
    const inverse = floorMod(u, step); // (modulus / g)·u ≡ 1 (mod m / g)
    steps.set(i, INVERSE, inverse);
    const k = floorMod(Math.floor(difference / g), step) * inverse % step;
    steps.set(i, K, k);
    x = x + modulus * k;
    modulus = Math.floor(modulus / g) * m; // the least common multiple of the moduli so far
    steps.set(i, X, x);
    steps.set(i, MODULUS, modulus);
    t.note(`x = ${x} works for congruences 1 to ${i + 1}, and so does every number that differs from it by a multiple of ${modulus}`);
  }
  steps.mark(count - 1, X, 'path');
  steps.mark(count - 1, MODULUS, 'path');
  for (let i = 0; i < count; i++) { // check: divide x by each modulus
    const m = table.get(i, M);
    table.set(i, CHECK, x % m);
    table.mark(i, CHECK, 'done');
  }
  return [x, modulus];
}

interface Input {
  congruences: number[][];
}

export function run(input: Input, t: Tracer): void {
  chineseRemainder(input.congruences, t);
}
