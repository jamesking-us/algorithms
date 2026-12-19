// Bubble sort, stopping early when a pass makes no swap.
import type { TracedArray, Tracer } from '#algoviz';

export function bubbleSort(a: TracedArray): void {
  let end = a.size() - 1; // everything after `end` is in its final position
  let swapped = true;
  while (end > 0 && swapped) {
    swapped = false;
    for (let j = 0; j < end; j++) {
      if (a.less(j + 1, j)) {
        a.swap(j, j + 1);
        swapped = true;
      }
    }
    a.mark(end, 'done');
    end -= 1;
  }
  for (let i = end; i >= 0; i--) { // no swap in the last pass: the rest is in order too
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  bubbleSort(t.array('a', input.values));
}
