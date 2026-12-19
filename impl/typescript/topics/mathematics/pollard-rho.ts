// Pollard's rho: find a factor of n by following x → x² + c (mod n) at two speeds until the gap between them shares a factor with n.
import type { Tracer } from '#algoviz';

const X = 0; // the columns of each attempt's table
const Y = 1;
const GAP = 2;
const GCD = 3;
const X_MOD = 4;
const Y_MOD = 5;
const MOST_ATTEMPTS = 20;

function gcd(a: number, b: number): number {
  while (b !== 0) {
    [a, b] = [b, a % b];
  }
  return a;
}

/** The next number in the sequence. n is below 2^31, so x·x is below 2^62: more than a double holds exactly. */
function step(x: number, c: number, n: number): number {
  return Number((BigInt(x) * BigInt(x) + BigInt(c)) % BigInt(n));
}

/** How many steps the attempt with this c takes, so that its table has a row for each. */
function countSteps(n: number, c: number, start: number): number {
  let x = start;
  let y = start;
  let d = 1;
  let steps = 0;
  while (d === 1) {
    x = step(x, c, n);
    y = step(step(y, c, n), c, n);
    d = gcd(Math.abs(x - y), n);
    steps += 1;
  }
  return steps;
}

/** Run one attempt: return a factor of n found by Floyd's cycle detection, or n itself if the attempt fails. */
function attempt(n: number, c: number, start: number, t: Tracer): number {
  const rows = countSteps(n, c, start) + 1;
  const table = t.table(`c = ${c}`, Array.from({ length: rows }, (_, i) => String(i)), ['x', 'y', '|x − y|', 'gcd', 'x mod p', 'y mod p']);
  let x = start; // the tortoise x moves one step at a time, the hare y two
  let y = start;
  table.set(0, X, x);
  table.set(0, Y, y);
  let d = 1;
  let i = 0;
  while (d === 1) {
    x = step(x, c, n);
    y = step(step(y, c, n), c, n);
    i += 1;
    table.set(i, X, x);
    table.set(i, Y, y);
    const gap = Math.abs(x - y);
    table.set(i, GAP, gap);
    // Modulo an unknown prime factor p the sequence repeats long before it does modulo n. Once x and y
    // have met modulo p, p divides their gap, and the greatest common divisor gives it away.
    d = gcd(gap, n);
    table.set(i, GCD, d);
  }
  if (d === n) {
    table.mark(i, GCD, 'rejected');
    t.note(`x and y met modulo n itself, so the gcd is ${n}: no factor this time. Try again with c = ${c + 1}`);
    return d;
  }
  table.mark(i, GCD, 'path');
  t.note(`${d} divides ${n}. Modulo ${d}, the two sequences had already met while x and y were still different`);
  for (let row = 0; row < rows; row++) {
    table.set(row, X_MOD, table.value(row, X) % d);
    table.set(row, Y_MOD, table.value(row, Y) % d);
  }
  table.mark(i, X_MOD, 'path');
  table.mark(i, Y_MOD, 'path');
  return d;
}

/** Return a factor of n other than 1 and n, or n if every attempt fails. n must be odd, composite and below 2^31. */
function pollardRho(n: number, start: number, t: Tracer): number {
  for (let c = 1; c <= MOST_ATTEMPTS; c++) {
    t.set('c', c);
    const d = attempt(n, c, start, t);
    if (d !== n) {
      t.note(`${n} = ${d} × ${Math.floor(n / d)}`);
      return d;
    }
  }
  return n;
}

interface Input {
  n: number;
  start: number;
}

export function run(input: Input, t: Tracer): void {
  pollardRho(input.n, input.start, t);
}
