// RSA, small enough to follow: make a key from two primes, then encrypt, decrypt and sign by raising numbers to powers modulo n.
import type { TracedGrid, Tracer } from '#algoviz';

const P = 0; // the columns of the key
const Q = 1;
const N = 2;
const PHI = 3;
const E = 4;
const D = 5;
const QUOTIENT = 0; // the columns of the Euclid table
const REMAINDER = 1;
const MULTIPLE = 2;

function gcd(a: number, b: number): number {
  while (b !== 0) {
    [a, b] = [b, a % b];
  }
  return a;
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

/**
 * Return the d below phi with e·d leaving 1 when divided by phi, by the extended Euclidean algorithm.
 *
 * e and phi must share no factor. Only the multiple of e is kept: every row has r ≡ e·y, modulo phi.
 */
function inverse(e: number, phi: number, t: Tracer): number {
  const rows = countDivisions(phi, e) + 2;
  const table = t.table('euclid', Array.from({ length: rows }, (_, i) => String(i)), ['q', 'r', 'y']);
  let oldR = phi; // phi ≡ e·0
  let oldY = 0;
  table.set(0, REMAINDER, oldR);
  table.set(0, MULTIPLE, oldY);
  let r = e; // e ≡ e·1
  let y = 1;
  table.set(1, REMAINDER, r);
  table.set(1, MULTIPLE, y);
  let i = 1; // the row that holds r and y
  while (r !== 0) {
    const q = Math.floor(oldR / r);
    // The row before, minus q times this row: the congruence stays true.
    [oldR, r] = [r, oldR - q * r];
    [oldY, y] = [y, oldY - q * y];
    i += 1;
    table.set(i, QUOTIENT, q);
    table.set(i, REMAINDER, r);
    table.set(i, MULTIPLE, y);
  }
  // The last remainder before 0 is the common divisor, 1, so 1 ≡ e·oldY.
  table.mark(i - 1, REMAINDER, 'path');
  table.mark(i - 1, MULTIPLE, 'path');
  let d = oldY;
  if (d < 0) {
    d += phi; // the same number modulo phi, brought into the range 0 to phi - 1
  }
  t.note(`${e} × ${d} leaves 1 when divided by ${phi}: d = ${d}`);
  return d;
}

/**
 * Return the key table, n, e and d. The public key is n and e; the private key is n and d.
 *
 * p and q must be different odd primes with a product below 2^31. If e shares a factor with
 * (p - 1)(q - 1), the next odd numbers are tried.
 */
function makeKey(p: number, q: number, e: number, t: Tracer): [TracedGrid, number, number, number] {
  const key = t.table('key', ['key'], ['p', 'q', 'n', 'φ', 'e', 'd']);
  key.set(0, P, p);
  key.set(0, Q, q);
  const n = p * q;
  key.set(0, N, n);
  const phi = (p - 1) * (q - 1); // how many numbers below n share no factor with n
  key.set(0, PHI, phi);
  t.note(`For every m below n and every k, m to the power k·${phi} + 1 leaves m when divided by n`);
  let common = gcd(e, phi);
  while (common !== 1) {
    t.note(`${e} and ${phi} share the factor ${common}, so ${e} has no inverse modulo ${phi}: try ${e + 2}`);
    e += 2;
    common = gcd(e, phi);
  }
  key.set(0, E, e);
  const d = inverse(e, phi, t);
  key.set(0, D, d);
  // e·d = k·phi + 1, so raising to e and then to d gives back what was there.
  for (const column of [N, E]) {
    key.mark(0, column, 'done');
  }
  key.mark(0, D, 'path');
  t.note(`Publish n = ${n} and e = ${e}; keep d secret. Without p and q, finding d means factoring n`);
  return [key, n, e, d];
}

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

/** a * b % m, exactly: a product below 2^62 needs more digits than a double holds. */
function mulMod(a: number, b: number, m: number): number {
  return Number(BigInt(a) * BigInt(b) % BigInt(m));
}

/**
 * Return base to the power exponent, modulo modulus, squaring once for each bit of the exponent.
 *
 * The modulus must be below 2^31, so that every product is below 2^62.
 */
function powerMod(base: number, exponent: number, modulus: number, name: string, t: Tracer): number {
  const digits = binaryDigits(exponent);
  const places = Array.from({ length: digits.length }, (_, i) => String(digits.length - 1 - i)); // the bit under k is worth 2^k
  const bits = t.grid('bits of ' + name, { values: [digits], row_labels: [name], col_labels: places });
  let result = 1 % modulus;
  let square = base % modulus; // the base to the power 1, then 2, 4, 8, ...
  t.set('result', result);
  t.set('square', square);
  for (let i = digits.length - 1; i >= 0; i--) { // from the least significant bit
    if (bits.get(0, i) === 1) {
      result = mulMod(result, square, modulus); // this power of two is part of the exponent
      bits.mark(0, i, 'path');
      t.set('result', result);
    }
    if (i > 0) { // after the last bit, another square would never be used
      square = mulMod(square, square, modulus);
      t.set('square', square);
    }
  }
  t.set('square', null);
  t.set('result', null);
  return result;
}

interface Input {
  p: number;
  q: number;
  e: number;
  message?: number;
  digest?: number;
}

export function run(input: Input, t: Tracer): void {
  const [key, n, e, d] = makeKey(input.p, input.q, input.e, t);
  if (input.message !== undefined) {
    const message = input.message;
    t.set('message', message);
    t.note(`Encrypt ${message}: raise it to the power e = ${e}, modulo n. Anyone with the public key can`);
    key.get(0, E);
    const cipher = powerMod(message, e, n, 'e', t);
    t.set('ciphertext', cipher);
    t.note(`Decrypt ${cipher}: raise it to the power d = ${d}, modulo n. Only the holder of d can`);
    key.get(0, D);
    const plain = powerMod(cipher, d, n, 'd', t);
    t.set('decrypted', plain);
    t.note(`${message} to the power e·d is ${plain} again, modulo n: the message is back`);
  } else {
    const digest = input.digest!;
    t.set('digest', digest);
    t.note(`Sign ${digest}: raise it to the power d = ${d}, modulo n. Only the holder of d can`);
    key.get(0, D);
    const signature = powerMod(digest, d, n, 'd', t);
    t.set('signature', signature);
    t.note(`Check ${signature}: raise it to the power e = ${e}, modulo n. Anyone with the public key can`);
    key.get(0, E);
    const check = powerMod(signature, e, n, 'e', t);
    t.set('checked', check);
    if (check === digest) {
      t.note(`The check gives ${digest} back: the signature was made with d`);
    } else {
      t.note(`The check gives ${check}, not ${digest}: the signature is not valid`);
    }
  }
}
