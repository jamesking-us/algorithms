// Continued fractions: write x as a0 + 1/(a1 + 1/(a2 + ...)), and cut the expansion short for the best
// rational approximations of x.
//
// Each term is the whole part of what is left, and the next step expands one over the fractional part.
// For a fraction this is Euclid's algorithm. For (P + √D)/Q it stays exact in whole numbers, because
// one over such a number is again of that form. The convergents p/q, the expansion cut after each term,
// come from p_k = a_k·p_(k−1) + p_(k−2), and likewise for q, and they close in on x from alternate sides.
import type { TracedGrid, TracedPlot, Tracer } from '#algoviz';

// The columns of the table.
const TOP = 0;
const BOTTOM = 1;
const A = 2;
const P = 3;
const Q = 4;
const VALUE = 5;
const ERROR = 6;

/**
 * The square root by Newton's iteration.
 *
 * Written out, with a fixed number of steps, so that all four languages of this site compute
 * exactly the same digits. In your own code, call the library's sqrt.
 */
function squareRoot(value: number): number {
  if (value <= 0.0) {
    return 0.0;
  }
  let root = (value + 1.0) / 2.0; // never below the true root
  for (let i = 0; i < 60; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

/** The largest whole number whose square is at most n. */
function wholeRoot(n: number): number {
  let s = 0;
  while ((s + 1) * (s + 1) <= n) {
    s++;
  }
  return s;
}

/** Record term a in row k, and the convergent it completes: p_k = a·p_(k−1) + p_(k−2), likewise q. */
function addConvergent(table: TracedGrid, chart: TracedPlot, k: number, a: number, convergents: [number, number][],
  x: number): void {
  const [pBefore, qBefore] = convergents[convergents.length - 1];
  const [pTwo, qTwo] = convergents[convergents.length - 2];
  const p = a * pBefore + pTwo;
  const q = a * qBefore + qTwo;
  convergents.push([p, q]);
  table.set(k, A, a);
  table.set(k, P, p);
  table.set(k, Q, q);
  const value = p / q;
  table.setReal(k, VALUE, value);
  chart.add('p/q', k, value);
  table.setReal(k, ERROR, value - x); // the sign alternates: below x, above, below, ...
  if (value === x) {
    table.mark(k, VALUE, 'path');
  }
}

/** Return the terms of numerator/denominator (both positive): Euclid's algorithm, keeping the quotients. */
function expandFraction(numerator: number, denominator: number, table: TracedGrid, chart: TracedPlot, t: Tracer): number[] {
  const x = numerator / denominator;
  const convergents: [number, number][] = [[0, 1], [1, 0]]; // p_(−2)/q_(−2) and p_(−1)/q_(−1), which start the recurrence
  const terms: number[] = [];
  let top = numerator;
  let bottom = denominator;
  let k = 0;
  while (bottom !== 0) {
    table.set(k, TOP, top);
    table.set(k, BOTTOM, bottom);
    const a = Math.floor(top / bottom); // the whole part of top/bottom
    terms.push(a);
    addConvergent(table, chart, k, a, convergents, x);
    [top, bottom] = [bottom, top - a * bottom]; // one over the fractional part: bottom/(top mod bottom)
    k++;
  }
  t.note(`The remainder is 0 after ${k} terms: a fraction has a finite expansion, and its last convergent is ` +
    'the fraction in lowest terms');
  return terms;
}

/**
 * Return the first count terms of (p0 + √d)/q0.
 *
 * d is not a perfect square, q0 > 0 divides d − p0², and the number is √d itself (p0 = 0, q0 = 1) or
 * reduced (above 1, with its conjugate (p0 − √d)/q0 between −1 and 0). Then every P and Q stays positive.
 */
function expandQuadratic(p0: number, d: number, q0: number, count: number, table: TracedGrid, chart: TracedPlot,
  t: Tracer): number[] {
  const x = (p0 + squareRoot(d)) / q0;
  const s = wholeRoot(d);
  const convergents: [number, number][] = [[0, 1], [1, 0]];
  const terms: number[] = [];
  let p = p0;
  let q = q0;
  for (let k = 0; k < count; k++) {
    table.set(k, TOP, p);
    table.set(k, BOTTOM, q);
    const a = Math.floor((p + s) / q); // the whole part of (p + √d)/q, since √d lies between s and s + 1
    terms.push(a);
    addConvergent(table, chart, k, a, convergents, x);
    // (p + √d)/q − a = (√d − (a·q − p))/q, and one over it is (a·q − p + √d) / ((d − (a·q − p)²)/q).
    p = a * q - p;
    q = Math.floor((d - p * p) / q);
  }
  t.note("The terms of a quadratic irrational repeat for ever: Lagrange's theorem");
  return terms;
}

/** How many terms a fraction has, so that the table has a row for each. */
function countTerms(numerator: number, denominator: number): number {
  let count = 0;
  while (denominator !== 0) {
    [numerator, denominator] = [denominator, numerator % denominator];
    count++;
  }
  return count;
}

interface Input {
  numerator?: number;
  denominator?: number;
  P?: number;
  D?: number;
  Q?: number;
  terms?: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Exactly x');
  const chart = t.plot('convergents', ['p/q', 'x'], 'k', 'value');
  let x: number;
  let rows: number;
  let top: string;
  let bottom: string;
  if (input.numerator !== undefined) {
    x = input.numerator / input.denominator!;
    rows = countTerms(input.numerator, input.denominator!);
    top = 'dividend';
    bottom = 'divisor';
  } else {
    x = (input.P! + squareRoot(input.D!)) / input.Q!;
    rows = input.terms!;
    top = 'P';
    bottom = 'Q';
  }
  t.set('x', x);
  chart.add('x', 0, x);
  chart.add('x', rows - 1, x);
  const rowLabels: string[] = [];
  for (let k = 0; k < rows; k++) {
    rowLabels.push(String(k));
  }
  const table = t.table('expansion', rowLabels, [top, bottom, 'a', 'p', 'q', 'p/q', 'p/q - x']);
  if (input.numerator !== undefined) {
    expandFraction(input.numerator, input.denominator!, table, chart, t);
  } else {
    expandQuadratic(input.P!, input.D!, input.Q!, rows, table, chart, t);
  }
}
