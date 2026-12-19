// Shamir secret sharing over a small prime field. The secret is the constant term of a random polynomial of
// degree k - 1; share x is the polynomial's value at x. Any k shares rebuild the secret by Lagrange interpolation
// at x = 0, while k - 1 shares fit every possible secret equally well.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

// Columns of the interpolation table.
const X = 0;
const Y = 1;
const NUMERATOR = 2;
const DENOMINATOR = 3;
const INVERSE = 4;
const TERM = 5;

/** The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p. */
function inverse(a: number, p: number): number {
  let rOld = a;
  let r = p;
  let sOld = 1;
  let s = 0; // rOld = sOld * a (mod p) and r = s * a (mod p) throughout
  while (r !== 0) {
    const q = Math.floor(rOld / r);
    [rOld, r] = [r, rOld - q * r];
    [sOld, s] = [s, sOld - q * s];
  }
  return ((sOld % p) + p) % p;
}

/** A short public fingerprint of the secret: the low 16 bits of the 32-bit FNV-1a hash of its decimal digits. */
function checkValue(secret: number): number {
  let h = 2166136261;
  for (const ch of String(secret)) {
    h = (h ^ ch.charCodeAt(0)) >>> 0;
    h = Math.imul(h, 16777619) >>> 0; // the product modulo 2^32
  }
  return h & 0xFFFF;
}

function hex4(value: number): string {
  return value.toString(16).padStart(4, '0');
}

/** The polynomial's value at x, by Horner's rule, modulo p. */
function evaluate(coefficients: number[], x: number, p: number): number {
  let value = 0;
  for (let i = coefficients.length - 1; i >= 0; i--) {
    value = (value * x + coefficients[i]) % p;
  }
  return value;
}

/**
 * The value at `at` of the one polynomial of degree below xs.length through the points, by Lagrange's formula:
 * the sum over the points j of y_j times the product of (at - x_m) / (x_j - x_m) over the other points m.
 * With a table, each point's working is shown in its row.
 */
function interpolate(xs: number[], ys: number[], at: number, p: number, work: TracedGrid | null): number {
  let total = 0;
  for (let j = 0; j < xs.length; j++) {
    let numerator = 1;
    let denominator = 1;
    for (let m = 0; m < xs.length; m++) {
      if (m !== j) {
        numerator = numerator * ((at - xs[m] + p) % p) % p;
        denominator = denominator * ((xs[j] - xs[m] + p) % p) % p;
      }
    }
    const inv = inverse(denominator, p);
    const term = ys[j] * numerator % p * inv % p;
    if (work !== null) {
      work.set(j, NUMERATOR, numerator);
      work.set(j, DENOMINATOR, denominator);
      work.set(j, INVERSE, inv);
      work.set(j, TERM, term);
    }
    total = (total + term) % p;
  }
  return total;
}

/** Choose the polynomial and hand out shares 1 to n. Returns the shares table. */
function deal(secret: number, k: number, n: number, p: number, prng: Prng, t: Tracer): TracedGrid {
  const coefficients = [secret];
  const names = ['a0'];
  for (let j = 1; j < k; j++) {
    coefficients.push(prng.nextInt(p));
    names.push(`a${j}`);
  }
  t.labelledArray('coefficients', coefficients, names);
  const columns: string[] = [];
  for (let x = 1; x <= n; x++) {
    columns.push(`x=${x}`);
  }
  const shares = t.table('shares', ['dealt', 'received'], columns);
  for (let x = 1; x <= n; x++) {
    shares.set(0, x - 1, evaluate(coefficients, x, p));
  }
  return shares;
}

/**
 * Deal the shares, then try to rebuild the secret from the ones listed in `use`. Returns what was rebuilt,
 * or -1 if too few shares were used.
 */
function shamir(input: Input, t: Tracer): number {
  const p = input.prime;
  const k = input.k;
  const n = input.n;
  const secret = input.secret;
  t.set('modulus', p);
  t.note(`The secret, ${secret}, is a0, the constant term of a polynomial of degree ${k - 1} whose other ` +
    `coefficients are random. Share x is the polynomial's value at x, for x = 1 to ${n}`);
  const shares = deal(secret, k, n, p, new Prng(input.seed), t);
  const check = checkValue(secret);
  t.set('check value', hex4(check));
  const use = input.use;
  const xs: number[] = [];
  const ys: number[] = [];
  for (const x of use) {
    let y = shares.value(0, x - 1);
    for (const [badX, badY] of input.corrupt) {
      if (badX === x) {
        y = badY;
      }
    }
    shares.set(1, x - 1, y);
    if (y !== shares.value(0, x - 1)) {
      shares.mark(1, x - 1, 'target');
    }
    xs.push(x);
    ys.push(y);
  }
  if (use.length < k) {
    return guess(xs, ys, n, p, t);
  }
  const rows: string[] = [];
  for (let j = 0; j < k; j++) {
    rows.push(`share x=${xs[j]}`);
  }
  const work = t.table('interpolation', rows, ['x', 'y', 'numerator', 'denominator', 'inverse', 'term']);
  t.note(`Any ${k} shares fix the polynomial. Its value at x = 0 is the secret: Lagrange's formula with x = 0`);
  for (let j = 0; j < k; j++) {
    work.set(j, X, xs[j]);
    work.set(j, Y, ys[j]);
  }
  const rebuilt = interpolate(xs.slice(0, k), ys.slice(0, k), 0, p, work);
  t.set('rebuilt secret', rebuilt);
  if (checkValue(rebuilt) === check) {
    t.note(`The rebuilt secret is ${rebuilt}, and its fingerprint matches the check value ${hex4(check)}`);
  } else {
    t.note(`The rebuilt secret is ${rebuilt}, but its fingerprint is ${hex4(checkValue(rebuilt))}, not the published ` +
      `${hex4(check)}: some share is wrong. Interpolation alone cannot tell which`);
  }
  return rebuilt;
}

/**
 * With one share too few, try every candidate secret: each gives a different polynomial through the shares,
 * so each implies a different value for a share nobody has shown. All are equally possible.
 */
function guess(xs: number[], ys: number[], n: number, p: number, t: Tracer): number {
  let unseen = 1;
  while (unseen <= n && xs.includes(unseen)) {
    unseen++;
  }
  t.note(`Only ${xs.length} shares. Try each possible secret s: the polynomial through (0, s) and the shares exists ` +
    `for every s. Below, the value it gives share ${unseen}`);
  const labels: string[] = [];
  for (let s = 0; s < p; s++) {
    labels.push(String(s));
  }
  const implied = t.labelledArray(`share ${unseen} for each guess`, new Array<number>(p).fill(0), labels);
  for (let s = 0; s < p; s++) {
    const value = interpolate([0, ...xs], [s, ...ys], unseen, p, null);
    implied.set(s, value);
  }
  t.note(`Every guess fits, and each gives share ${unseen} a different value: the ${xs.length} shares say nothing at all ` +
    'about the secret');
  return -1;
}

interface Input {
  prime: number;
  k: number;
  n: number;
  secret: number;
  seed: number;
  use: number[];
  corrupt: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Corrupted');
  shamir(input, t);
}
