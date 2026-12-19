// Kahan summation: carry the low-order part that each floating-point addition rounds away in a second variable,
// the compensation, and feed it back into the next addition. Compared with adding naively, adding the smallest
// first and adding in pairs, against the exact sum.
//
// The terms are whole numbers, so every sum the doubles produce is a whole number too, and the exact sum is
// computed with 64-bit integers. Doubles hold every whole number up to 2^53 exactly; above it they are 2 apart.
import type { Tracer } from '#algoviz';

/** The sum of values[lo:hi], as the sum of its two halves. */
function pairwise(values: number[], lo: number, hi: number): number {
  if (hi - lo === 1) {
    return values[lo];
  }
  const mid = Math.floor((lo + hi) / 2);
  const left = pairwise(values, lo, mid);
  const right = pairwise(values, mid, hi);
  return left + right;
}

/** The terms in order of size, smallest first, ties in their original order (insertion sort). */
function smallestFirst(terms: number[]): number[] {
  const order = [...terms];
  for (let i = 1; i < order.length; i++) {
    let k = i;
    while (k > 0 && Math.abs(order[k - 1]) > Math.abs(order[k])) {
      [order[k - 1], order[k]] = [order[k], order[k - 1]];
      k--;
    }
  }
  return order;
}

/**
 * Add the terms four ways and return the error of each (naive, smallest first, pairwise and Kahan), and last
 * the error of the double nearest to the exact sum.
 *
 * The exact sums pass 2^53, where a number loses whole units, so they are bigints. Every term is exactly a
 * double, and so is every sum the doubles produce, so BigInt reads each of them without loss.
 */
function summation(terms: number[], t: Tracer): number[] {
  const n = terms.length;
  const chart = t.plot('running error', ['naive', 'smallest first', 'Kahan', 'compensation'], 'terms added',
    'computed - exact', { steps: ['naive', 'smallest first', 'Kahan', 'compensation'] });
  const table = t.table('results', ['naive', 'smallest first', 'pairwise', 'Kahan', 'nearest double'], ['error']);
  const ordered = smallestFirst(terms);
  let exact = 0n; // the true running sum, in 64-bit integers
  let exactSorted = 0n;
  let naive = 0.0;
  let sortedSum = 0.0;
  let total = 0.0; // Kahan's running sum
  let c = 0.0; // Kahan's compensation: minus the part of the sum that has been rounded away
  for (let i = 0; i < n; i++) {
    const x = terms[i];
    exact += BigInt(terms[i]);
    exactSorted += BigInt(ordered[i]);
    naive = naive + x;
    sortedSum = sortedSum + ordered[i];
    const y = x - c; // the term, corrected by what the last addition lost
    const s = total + y; // big + small: the low bits of y are lost here
    c = (s - total) - y; // (what was really added) - (what we meant to add)
    total = s;
    chart.add('naive', i + 1, Number(BigInt(Math.trunc(naive)) - exact));
    chart.add('smallest first', i + 1, Number(BigInt(Math.trunc(sortedSum)) - exactSorted));
    chart.add('Kahan', i + 1, Number(BigInt(Math.trunc(total)) - exact));
    chart.add('compensation', i + 1, -Math.trunc(c));
  }
  const inPairs = pairwise([...terms], 0, n);
  const results = [naive, sortedSum, inPairs, total].map((v) => BigInt(Math.trunc(v)));
  const errors: number[] = [];
  for (let row = 0; row < 4; row++) {
    const error = Number(results[row] - exact);
    errors.push(error);
    table.set(row, 0, error);
    table.mark(row, 0, error === 0 ? 'done' : 'rejected');
  }
  // The exact sum rounded once: the best any sum of doubles can return. Number rounds a bigint to the nearest
  // double, ties to even, as Python's float does.
  const nearest = BigInt(Number(exact));
  table.set(4, 0, Number(nearest - exact));
  t.set('exact sum', exact.toString());
  errors.push(Number(nearest - exact));
  return errors;
}

interface Input {
  terms: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Exact');
  t.legend('rejected', 'Off');
  const terms = input.terms;
  t.note(`Add ${terms.length} whole numbers in doubles. Up to 2^53 = 9007199254740992 doubles are 1 apart, above it ` +
    '2 apart, and so on: a sum that falls between two doubles is rounded to the nearer one');
  const errors = summation(terms, t);
  t.set('naive error', errors[0]);
  t.set('Kahan error', errors[3]);
  t.note(`Off by: naive ${errors[0]}, smallest first ${errors[1]}, pairwise ${errors[2]}, Kahan ${errors[3]}`);
  if (errors[4] === 0) {
    t.note('The exact sum is itself a double, so a perfect method would be off by 0');
  } else {
    t.note(`The exact sum falls between two doubles: the nearer is off by ${errors[4]}, and no method can do better`);
  }
  if (errors[3] !== errors[4]) {
    let size = 0n;
    for (const v of terms) {
      size += BigInt(Math.abs(v));
    }
    t.note(`Kahan's promise is an error of about two roundings of the sum of the sizes of the terms, ${size} here, ` +
      'not of the sum itself: when terms cancel, the compensation is rounded away too');
  }
}
