// Fibonacci search: split a sorted range at Fibonacci numbers, using only addition and subtraction.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Return an index of target in the sorted array a, or -1 if it is absent.
 *
 * fib, fib1 and fib2 are three consecutive Fibonacci numbers, fib = fib1 + fib2. The part
 * still to search starts after `offset` and is fib long (it may run past the end).
 */
export function fibonacciSearch(a: TracedArray, t: Tracer, target: number): number {
  t.set('target', target);
  const n = a.size();
  let fib2 = 0;
  let fib1 = 1;
  let fib = fib2 + fib1;
  while (fib < n) { // the smallest Fibonacci number that is at least n
    fib2 = fib1;
    fib1 = fib;
    fib = fib2 + fib1;
  }
  show(t, fib, fib1, fib2);
  let offset = -1;
  a.range('search', 0, n - 1);

  while (fib > 1) {
    const i = Math.min(offset + fib2, n - 1); // the probe: fib2 places into the range
    a.pointer('probe', i);
    const value = a.get(i);
    if (value === target) {
      a.mark(i, 'path');
      return i;
    }
    if (value < target) {
      // Keep the right part, fib1 long: step all three down by one.
      fib = fib1;
      fib1 = fib2;
      fib2 = fib - fib1;
      offset = i;
      a.pointer('offset', offset);
    } else {
      // Keep the left part, fib2 long: step all three down by two.
      fib = fib2;
      fib1 = fib1 - fib2;
      fib2 = fib - fib1;
    }
    show(t, fib, fib1, fib2);
    a.range('search', offset + 1, Math.min(offset + fib, n - 1));
  }

  // One element may be left, just after offset.
  if (fib1 === 1 && offset + 1 < n) {
    a.pointer('probe', offset + 1);
    if (a.get(offset + 1) === target) {
      a.mark(offset + 1, 'path');
      return offset + 1;
    }
  }
  a.pointer('probe', -1);
  a.range('search', 1, 0);
  t.note('Nothing is left to search: the target is not in the array');
  return -1;
}

function show(t: Tracer, fib: number, fib1: number, fib2: number): void {
  t.set('fib', fib);
  t.set('fib1', fib1);
  t.set('fib2', fib2);
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  fibonacciSearch(t.array('a', input.values), t, input.target);
}
