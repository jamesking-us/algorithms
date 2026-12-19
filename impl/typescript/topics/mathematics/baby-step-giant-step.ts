// Baby-step giant-step: solve a^x ≡ b (mod p) in about √p steps instead of p.
//
// Write the unknown exponent as x = i·m + j with m about √p and 0 ≤ i, j < m. Then a^x = b becomes
// a^j = b · a^(−m·i). Store the m baby steps a^0, a^1, ..., a^(m−1) in a hash table, then take giant
// steps b, b·a^(−m), b·a^(−2m), ... and look each one up. The first match gives x.
import type { TracedBuckets, TracedGrid, Tracer } from '#algoviz';

// The rows of the steps table.
const BABY = 0;
const GIANT = 1;

/** x * y mod m, exactly: the product of two numbers below 2^31 can pass 2^53, so it is taken as a bigint. */
function mulMod(x: number, y: number, m: number): number {
  return Number((BigInt(x) * BigInt(y)) % BigInt(m));
}

/** base to the power exponent, modulo modulus, by repeated squaring. The modulus is below 2^31. */
function powerMod(base: number, exponent: number, modulus: number): number {
  let result = 1 % modulus;
  base %= modulus;
  while (exponent > 0) {
    if (exponent % 2 === 1) {
      result = mulMod(result, base, modulus);
    }
    base = mulMod(base, base, modulus);
    exponent = Math.floor(exponent / 2);
  }
  return result;
}

/** The exponent stored with key in the table, or −1 if key is not there. */
function find(table: TracedBuckets, key: number): number {
  const bucket = key % table.count();
  table.probe(bucket);
  for (let i = 0; i < table.size(bucket); i++) {
    if (table.key(bucket, i) === key) {
      return table.value(bucket, i)!;
    }
  }
  return -1;
}

/**
 * Return the smallest x ≥ 0 with a^x ≡ b (mod p), or null if there is none.
 *
 * p is a prime below 2^31, a and b are from 1 to p − 1, and the steps table has a column for each of
 * the m = ⌈√p⌉ steps.
 */
function discreteLog(a: number, b: number, p: number, table: TracedBuckets, steps: TracedGrid, t: Tracer): number | null {
  const m = steps.cols();
  t.set('m', m);
  // Baby steps: a^j for j = 0 .. m − 1, each stored with its exponent j.
  let value = 1;
  for (let j = 0; j < m; j++) {
    steps.set(BABY, j, value);
    if (find(table, value) >= 0) {
      steps.mark(BABY, j, 'rejected'); // a repeat: the smaller exponent is already stored
    } else {
      table.put(value % table.count(), value, j);
    }
    value = mulMod(value, a, p);
  }
  // Giant steps: b · a^(−m·i) for i = 0 .. m − 1. Multiplying by a^(−m) jumps the exponent back by m.
  const factor = powerMod(powerMod(a, p - 2, p), m, p); // a^(−m): by Fermat, a^(p−2) is the inverse of a
  t.set('a^(-m)', factor);
  let gamma = b % p;
  for (let i = 0; i < m; i++) {
    steps.set(GIANT, i, gamma);
    const j = find(table, gamma);
    if (j >= 0) {
      steps.mark(BABY, j, 'path');
      steps.mark(GIANT, i, 'path');
      const x = i * m + j;
      t.set('x', x);
      t.note(`${a}^${j} ≡ ${b} · ${a}^(-${m}·${i}) (mod ${p}), so ${a}^(${i}·${m} + ${j}) ≡ ${b}: x = ${x}`);
      return x;
    }
    steps.mark(GIANT, i, 'visited');
    gamma = mulMod(gamma, factor, p);
  }
  t.note(`No giant step meets a baby step: no power of ${a} is ${b} modulo ${p}`);
  return null;
}

/** m = ⌈√p⌉, the smallest m with m·m ≥ p, so that i·m + j covers every exponent below p. */
function stepsFor(p: number): number {
  let m = 1;
  while (m * m < p) {
    m++;
  }
  return m;
}

interface Input {
  a: number;
  b: number;
  p: number;
  buckets: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Repeat');
  const a = input.a;
  const b = input.b;
  const p = input.p;
  t.set('a', a);
  t.set('b', b);
  t.set('p', p);
  const m = stepsFor(p);
  const table = t.buckets('baby steps', input.buckets);
  const columns: string[] = [];
  for (let k = 0; k < m; k++) {
    columns.push(String(k));
  }
  const steps = t.table('steps', ['a^j', 'b·a^(-m·i)'], columns);
  discreteLog(a, b, p, table, steps, t);
}
