// Pancake sort: sort using only prefix reversals ("flips"), bringing the largest value to the top and then to the bottom.
import type { TracedArray, Tracer } from '#algoviz';

export function pancakeSort(a: TracedArray, t: Tracer): void {
  let flips = 0;
  t.set('flips', flips);
  for (let size = a.size(); size > 1; size--) { // a[size..] is sorted and final
    a.range('stack', 0, size - 1);
    let largest = 0;
    a.pointer('largest', largest);
    for (let i = 1; i < size; i++) {
      if (a.less(largest, i)) {
        largest = i;
        a.pointer('largest', largest);
      }
    }
    a.pointer('largest', -1);
    if (largest !== size - 1) {
      if (largest !== 0) {
        flip(a, largest); // the largest value to the front...
        flips++;
        t.set('flips', flips);
      }
      flip(a, size - 1); // ...and from there to the end of the stack
      flips++;
      t.set('flips', flips);
    }
    a.mark(size - 1, 'done');
  }
  a.range('stack', 0, -1);
  if (a.size() > 0) {
    a.mark(0, 'done');
  }
}

/** Reverse a[0..k], the only move allowed: a spatula under pancake k turns over everything above it. */
function flip(a: TracedArray, k: number): void {
  a.range('flip', 0, k);
  let i = 0;
  let j = k;
  while (i < j) {
    a.swap(i, j);
    i++;
    j--;
  }
  a.range('flip', 0, -1);
}

export function run(input: { values: number[] }, t: Tracer): void {
  pancakeSort(t.array('a', input.values), t);
}
