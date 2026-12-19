// Recursion and the call stack: two small recursive functions, watched one call at a time.
import type { TracedArray, Tracer } from '#algoviz';

/** n! is n times (n - 1)!, and 0! is 1. results[k] shows what the call for k returned. */
export function factorial(n: number, results: TracedArray, t: Tracer): number {
  t.enter('factorial', { n });
  results.pointer('n', n);
  let result: number;
  if (n === 0) {
    result = 1; // the base case: no further call
  } else {
    const smaller = factorial(n - 1, results, t);
    results.pointer('n', n);
    result = n * smaller; // this multiplication had to wait for the call to return
  }
  results.set(n, result);
  t.exit();
  return result;
}

/** The sum of values[i], values[i + 1], ... to the end. sums[k] shows what the call for k returned. */
export function sumFrom(values: TracedArray, i: number, sums: TracedArray, t: Tracer): number {
  t.enter('sum_from', { i });
  sums.pointer('i', i);
  let result: number;
  if (i === values.size()) {
    result = 0; // the base case: nothing is left to add
  } else {
    const first = values.get(i);
    const rest = sumFrom(values, i + 1, sums, t);
    sums.pointer('i', i);
    result = first + rest; // this addition had to wait for the call to return
  }
  sums.set(i, result);
  t.exit();
  return result;
}

export function run(input: { n?: number; values?: number[] }, t: Tracer): void {
  if (input.n !== undefined) {
    const n = input.n;
    const answer = factorial(n, t.array('results', new Array<number>(n + 1).fill(0)), t);
    t.set('factorial', answer);
  }
  if (input.values !== undefined) {
    const values = t.array('values', input.values);
    const answer = sumFrom(values, 0, t.array('sums', new Array<number>(values.size() + 1).fill(0)), t);
    t.set('sum', answer);
  }
}
