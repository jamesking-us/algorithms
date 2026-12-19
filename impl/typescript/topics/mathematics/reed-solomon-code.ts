// Reed-Solomon code over a small prime field. The k data symbols are the values of a polynomial of
// degree below k at x = 0, 1, ..., k - 1; the sender adds its values at more points, n in all. Any k
// of the n symbols fix the polynomial, so the receiver rebuilds the lost ones by Lagrange
// interpolation. All arithmetic is modulo the prime, where dividing means multiplying by an inverse.
import type { TracedGrid, Tracer } from '#algoviz';

// Rows of the symbols table.
const SENT = 0;
const RECEIVED = 1;
const DECODED = 2;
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

/** Whether two lists hold the same numbers in the same order. */
function sameList(a: number[], b: number[]): boolean {
  return a.length === b.length && a.every((v, i) => v === b[i]);
}

/** One block of n symbols modulo p, of which the first k are the data. */
class ReedSolomon {
  p: number;
  k: number;
  n: number;
  t: Tracer;
  symbols: TracedGrid;
  work: TracedGrid;
  xs: number[] = []; // the k points the polynomial is being drawn through
  ys: number[] = [];

  constructor(p: number, k: number, n: number, t: Tracer) {
    this.p = p;
    this.k = k;
    this.n = n;
    this.t = t;
    const columns: string[] = [];
    for (let x = 0; x < n; x++) {
      columns.push(`x=${x}`);
    }
    this.symbols = t.table('symbols', ['sent', 'received', 'decoded'], columns);
    const rows: string[] = [];
    for (let j = 0; j < k; j++) {
      rows.push(`point ${j + 1}`);
    }
    this.work = t.table('interpolation', rows, ['x', 'y', 'numerator', 'denominator', 'inverse', 'term']);
  }

  /** Take the symbols of `row` at the k positions `xs` as the points that fix the polynomial. */
  usePoints(row: number, xs: number[]): void {
    this.xs = xs;
    this.ys = [];
    xs.forEach((x, j) => {
      const y = this.symbols.get(row, x);
      this.ys.push(y);
      this.work.set(j, X, x);
      this.work.set(j, Y, y);
    });
  }

  /**
   * The value at x of the one polynomial of degree below k through the k points, by Lagrange's formula:
   * the sum over the points j of y_j times the product of (x - x_m) / (x_j - x_m) over the other points m.
   */
  evaluate(x: number): number {
    const p = this.p;
    let total = 0;
    for (let j = 0; j < this.k; j++) {
      let numerator = 1;
      let denominator = 1;
      for (let m = 0; m < this.k; m++) {
        if (m !== j) {
          numerator = numerator * ((x - this.xs[m] + p) % p) % p;
          denominator = denominator * ((this.xs[j] - this.xs[m] + p) % p) % p;
        }
      }
      const inv = inverse(denominator, p);
      const term = this.ys[j] * numerator % p * inv % p;
      this.work.set(j, NUMERATOR, numerator);
      this.work.set(j, DENOMINATOR, denominator);
      this.work.set(j, INVERSE, inv);
      this.work.set(j, TERM, term);
      total = (total + term) % p;
    }
    return total;
  }

  /** The n symbols to send: the data, then the polynomial's values at x = k, ..., n - 1. */
  encode(data: number[]): number[] {
    for (let x = 0; x < this.k; x++) {
      this.symbols.set(SENT, x, data[x]);
    }
    const points: number[] = [];
    for (let x = 0; x < this.k; x++) {
      points.push(x);
    }
    this.usePoints(SENT, points);
    for (let x = this.k; x < this.n; x++) {
      const value = this.evaluate(x);
      this.symbols.set(SENT, x, value);
    }
    const sent: number[] = [];
    for (let x = 0; x < this.n; x++) {
      sent.push(this.symbols.value(SENT, x));
    }
    return sent;
  }

  /** Copy the block to the receiver. Erased symbols arrive as gaps; corrupted ones arrive changed, unannounced. */
  transmit(erased: number[], corrupted: [number, number][]): void {
    for (let x = 0; x < this.n; x++) {
      if (erased.includes(x)) {
        this.symbols.setText(RECEIVED, x, '?');
        this.symbols.mark(RECEIVED, x, 'frontier');
      } else {
        this.symbols.set(RECEIVED, x, this.symbols.value(SENT, x));
      }
    }
    for (const [x, value] of corrupted) {
      this.symbols.set(RECEIVED, x, value);
      this.symbols.mark(RECEIVED, x, 'target');
    }
  }

  /**
   * Rebuild the data from the symbols that arrived. Returns "ok", "too few" or "inconsistent", and the data
   * (empty when too few symbols arrived; not to be trusted when the symbols are inconsistent).
   */
  decode(erased: number[]): [string, number[]] {
    const survivors: number[] = [];
    for (let x = 0; x < this.n; x++) {
      if (!erased.includes(x)) {
        survivors.push(x);
      }
    }
    if (survivors.length < this.k) {
      this.t.note(`Only ${survivors.length} symbols arrived, and ${this.k} are needed. Through ${survivors.length} points ` +
        `there are many polynomials of degree below ${this.k}: the data cannot be recovered`);
      return ['too few', []];
    }
    const used = survivors.slice(0, this.k);
    const spare = survivors.slice(this.k);
    this.usePoints(RECEIVED, used);
    for (let x = 0; x < this.k; x++) {
      if (used.includes(x)) {
        this.symbols.set(DECODED, x, this.ys[used.indexOf(x)]);
      } else {
        const value = this.evaluate(x);
        this.symbols.set(DECODED, x, value);
        this.symbols.mark(DECODED, x, 'done');
      }
    }
    // Every further symbol that arrived must lie on the same polynomial.
    let consistent = true;
    for (const x of spare) {
      const value = this.evaluate(x);
      this.symbols.set(DECODED, x, value);
      if (value === this.symbols.get(RECEIVED, x)) {
        this.symbols.mark(DECODED, x, 'visited');
      } else {
        this.symbols.mark(DECODED, x, 'path');
        consistent = false;
      }
    }
    const data: number[] = [];
    for (let x = 0; x < this.k; x++) {
      data.push(this.symbols.value(DECODED, x));
    }
    if (!consistent) {
      this.t.note(`The symbols that arrived do not lie on one polynomial of degree below ${this.k}: at least one is ` +
        'wrong. Finding which one takes more machinery than interpolation');
      return ['inconsistent', data];
    }
    return ['ok', data];
  }
}

interface Input {
  prime: number;
  data: number[];
  n: number;
  erased: number[];
  corrupted: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Erased');
  t.legend('target', 'Corrupted in transit');
  t.legend('done', 'Recovered');
  t.legend('visited', 'Spare symbol agrees');
  t.legend('path', 'Spare symbol disagrees');
  const data = input.data;
  const erased = input.erased;
  const code = new ReedSolomon(input.prime, data.length, input.n, t);
  t.set('modulus', input.prime);
  t.note(`The ${data.length} data symbols are the polynomial's values at x = 0 to ${data.length - 1}. ` +
    `Interpolate to get its values at x = ${data.length} to ${input.n - 1}`);
  code.encode(data);
  code.transmit(erased, input.corrupted);
  if (erased.length <= input.n - data.length) {
    t.note(`Draw the polynomial through the first ${data.length} symbols that arrived, and read off the rest`);
  }
  const [status, decoded] = code.decode(erased);
  if (status === 'ok') {
    if (!sameList(decoded, data)) {
      t.note('Nothing disagrees, but the data is wrong: too many symbols were corrupted for the spares to notice');
    } else if (erased.length === input.n - data.length) {
      t.note('The data is recovered. No spare symbol is left, so a corrupted one would have gone unnoticed');
    } else {
      t.note('The data is recovered, and every spare symbol agrees with the polynomial');
    }
  }
}
