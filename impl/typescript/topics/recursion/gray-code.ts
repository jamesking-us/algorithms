// Gray code: list every n-bit code so that neighbours differ in one bit, by reflecting and prefixing.
import type { TracedGrid, Tracer } from '#algoviz';

/**
 * Fill the first 2^bits rows of the last `bits` columns with the Gray code of that many bits.
 *
 * The code for `bits` is the code for `bits - 1` with a 0 in front, followed by the same code
 * in reverse order with a 1 in front.
 */
function reflectAndPrefix(codes: TracedGrid, t: Tracer, bits: number): void {
  t.enter('gray', { bits });
  if (bits > 0) {
    reflectAndPrefix(codes, t, bits - 1);
    const n = codes.cols() - 2; // the last two columns hold numbers, not bits
    const half = 1 << (bits - 1);
    const low = n - bits + 1; // the columns already filled, low..n-1
    for (let r = half; r < 2 * half; r++) {
      // Reflect: row r is a copy of the row the same distance above the middle line.
      const mirror = 2 * half - 1 - r;
      for (let c = low; c < n; c++) {
        const bit = codes.get(mirror, c);
        codes.set(r, c, bit);
      }
    }
    for (let r = 0; r < 2 * half; r++) {
      codes.set(r, n - bits, r < half ? 0 : 1); // prefix: 0 on the old half, 1 on the mirror
    }
  }
  t.exit();
}

/** Read each row as a number, compare it with i XOR (i >> 1), and mark the one bit that changed. */
function checkWithFormula(codes: TracedGrid): void {
  const n = codes.cols() - 2;
  let previous = 0; // the code in the row above
  for (let i = 0; i < codes.rows(); i++) {
    let value = 0;
    for (let c = 0; c < n; c++) {
      const bit = codes.get(i, c);
      value = 2 * value + bit;
    }
    codes.set(i, n, value);
    codes.set(i, n + 1, i ^ (i >> 1));
    if (i > 0) {
      let changed = value ^ previous; // a single bit: the one that differs from the row above
      let column = n - 1;
      while (changed > 1) {
        changed >>= 1;
        column -= 1;
      }
      codes.mark(i, column, 'path');
    }
    previous = value;
  }
}

export function run(input: { bits: number }, t: Tracer): void {
  const n = input.bits;
  const rows: string[] = [];
  for (let i = 0; i < 1 << n; i++) {
    rows.push(String(i));
  }
  const cols: string[] = [];
  for (let c = 0; c < n; c++) {
    cols.push(`b${n - 1 - c}`);
  }
  cols.push('code', 'xor'); // the code read as a number, and i XOR (i >> 1)
  const codes = t.table('codes', rows, cols);
  t.legend('path', 'The bit that changed');
  reflectAndPrefix(codes, t, n);
  checkWithFormula(codes);
}
