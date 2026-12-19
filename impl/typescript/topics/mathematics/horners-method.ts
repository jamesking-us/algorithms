// Horner's method: evaluate a polynomial with one multiplication and one addition per coefficient.
//
// Written out, 2x³ − 6x² + 2x − 1 is ((2x − 6)x + 2)x − 1: start with the leading coefficient, then
// repeatedly multiply by x and add the next one. The running values are also the coefficients of the
// quotient when the polynomial is divided by (x − c), which is why the same table is called synthetic division.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

/**
 * Return p(c). coefficients holds the polynomial's coefficients, the highest power first.
 *
 * Row 0 of the division table receives each running value times c, carried to the next column;
 * row 1 receives the running values. All but the last of these are the quotient of p(x) / (x − c),
 * and the last is the remainder, p(c).
 */
function horner(coefficients: TracedArray, c: number, division: TracedGrid, t: Tracer): number {
  let running = 0;
  let multiplications = 0;
  for (let i = 0; i < coefficients.size(); i++) {
    coefficients.pointer('next', i);
    const carried = running * c;
    if (i > 0) {
      multiplications++;
      division.set(0, i, carried);
    }
    running = carried + coefficients.get(i);
    division.set(1, i, running);
    coefficients.mark(i, 'done');
    t.set('value', running);
    t.set('multiplications', multiplications);
  }
  coefficients.pointer('next', -1);
  return running;
}

/** x − c as text: "x − 3", or "x + 2" when c is −2. */
function divisor(c: number): string {
  return c >= 0 ? `x − ${c}` : `x + ${-c}`;
}

interface Input {
  coefficients: number[];
  x: number;
}

export function run(input: Input, t: Tracer): void {
  const values = input.coefficients;
  const c = input.x;
  const n = values.length;
  const powers: string[] = [];
  for (let i = 0; i < n; i++) {
    const power = n - 1 - i;
    powers.push(power === 0 ? '1' : power === 1 ? 'x' : `x^${power}`);
  }
  const coefficients = t.array('coefficients', values);
  const division = t.table('division', [`carried × ${c}`, 'running value'], powers);
  t.set('x', c);
  const result = horner(coefficients, c, division, t);
  for (let i = 0; i < n - 1; i++) {
    division.mark(1, i, 'path');
  }
  division.mark(1, n - 1, 'target');
  if (result === 0) {
    t.note(`p(${c}) = 0, so ${divisor(c)} divides p exactly: the other running values are the quotient's coefficients`);
  } else {
    t.note(`p(${c}) = ${result}. It is also the remainder when p is divided by ${divisor(c)}; the other running values are the quotient`);
  }
}
