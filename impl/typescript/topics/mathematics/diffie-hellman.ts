// Diffie-Hellman key exchange, small enough to follow: two people agree on a secret number while everything they send is overheard.
import type { TracedGrid, Tracer } from '#algoviz';

// The columns of the public table: what an eavesdropper sees.
const P = 0;
const G = 1;
const A = 2;
const B = 3;
// The columns of the parties table.
const SECRET = 0;
const SENDS = 1;
const RECEIVES = 2;
const SHARED = 3;
// Its rows.
const ALICE = 0;
const BOB = 1;

/** x * y mod m, exactly: the product of two numbers below 2^31 can pass 2^53, so it is taken as a bigint. */
function mulMod(x: number, y: number, m: number): number {
  return Number((BigInt(x) * BigInt(y)) % BigInt(m));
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

/** A table of the bits of an exponent, the most significant on the left. */
function bitsOf(exponent: number, name: string, t: Tracer): TracedGrid {
  const digits = binaryDigits(exponent);
  const places: string[] = [];
  for (let k = digits.length - 1; k >= 0; k--) {
    places.push(String(k)); // the bit under k is worth 2^k
  }
  return t.grid('bits of ' + name, { values: [digits], row_labels: [name], col_labels: places });
}

/**
 * Return base to the power whose bits are in the table, modulo modulus, squaring once for each bit.
 *
 * The modulus must be below 2^31, so that every product is below 2^62.
 */
function powerMod(base: number, bits: TracedGrid, modulus: number, t: Tracer): number {
  const count = bits.cols();
  for (let i = 0; i < count; i++) {
    if (bits.value(0, i) === 1) {
      bits.mark(0, i, 'idle'); // clear the marks left by an earlier use of the same exponent
    }
  }
  let result = 1 % modulus;
  let square = base % modulus; // the base to the power 1, then 2, 4, 8, ...
  t.set('result', result);
  t.set('square', square);
  for (let i = count - 1; i >= 0; i--) { // from the least significant bit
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

/**
 * Run the exchange; return the table of what was sent in the open, and the shared secret.
 *
 * p is a prime below 2^31, g a number from 2 to p - 1, and a and b the secret exponents, from 1 to p - 2.
 */
function exchange(p: number, g: number, a: number, b: number, t: Tracer): [TracedGrid, number] {
  const pub = t.table('public', ['sent'], ['p', 'g', 'A', 'B']);
  pub.set(0, P, p);
  pub.set(0, G, g);
  const parties = t.table('parties', ['Alice', 'Bob'], ['secret', 'sends', 'receives', 'shared']);
  parties.set(ALICE, SECRET, a);
  parties.set(BOB, SECRET, b);
  const bitsA = bitsOf(a, 'a', t);
  const bitsB = bitsOf(b, 'b', t);

  t.note('Alice sends A = g^a mod p. Working back from A to a is the discrete logarithm problem');
  const aPublic = powerMod(g, bitsA, p, t);
  parties.set(ALICE, SENDS, aPublic);
  pub.set(0, A, aPublic);
  t.note('Bob sends B = g^b mod p');
  const bPublic = powerMod(g, bitsB, p, t);
  parties.set(BOB, SENDS, bPublic);
  pub.set(0, B, bPublic);

  parties.set(ALICE, RECEIVES, bPublic);
  parties.set(BOB, RECEIVES, aPublic);
  t.note('Alice raises B to her secret a: (g^b)^a = g^(a·b)');
  const aliceSecret = powerMod(bPublic, bitsA, p, t);
  parties.set(ALICE, SHARED, aliceSecret);
  t.note('Bob raises A to his secret b: (g^a)^b = g^(a·b), the same number');
  const bobSecret = powerMod(aPublic, bitsB, p, t);
  parties.set(BOB, SHARED, bobSecret);
  parties.mark(ALICE, SHARED, 'path');
  parties.mark(BOB, SHARED, 'path');
  return [pub, aliceSecret];
}

/** Find the shared secret from the public numbers alone, by trying every exponent x until g^x = A. Only for a small p. */
function eavesdrop(pub: TracedGrid, t: Tracer): number {
  const p = pub.get(0, P);
  const g = pub.get(0, G);
  const aPublic = pub.get(0, A);
  t.note(`An eavesdropper has p, g, A and B. Try g^x for x = 1, 2, 3, ... until it equals A = ${aPublic}`);
  const columns: string[] = [];
  for (let x = 1; x < p; x++) {
    columns.push(String(x));
  }
  const tries = t.table('g^x', ['g^x'], columns);
  let value = 1;
  let x = 0;
  while (true) { // A is a power of g, and g^(p - 1) = 1, so this stops by x = p - 1
    x++;
    value = mulMod(value, g, p);
    tries.set(0, x - 1, value);
    if (value === aPublic) {
      break;
    }
  }
  tries.mark(0, x - 1, 'target');
  t.note(`g^${x} = A, so ${x} does the work of Alice's secret: raise B to it`);
  const bPublic = pub.get(0, B);
  const secret = powerMod(bPublic, bitsOf(x, 'x', t), p, t);
  t.set('overheard secret', secret);
  return secret;
}

interface Input {
  p: number;
  g: number;
  a: number;
  b: number;
  eavesdrop?: boolean;
}

export function run(input: Input, t: Tracer): void {
  const [pub] = exchange(input.p, input.g, input.a, input.b, t);
  if (input.eavesdrop ?? false) {
    eavesdrop(pub, t);
  }
}
