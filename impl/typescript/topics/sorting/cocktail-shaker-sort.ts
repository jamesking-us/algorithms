// Cocktail shaker sort: bubble sort with passes in both directions, so small values travel as fast as large ones.
import type { TracedArray, Tracer } from '#algoviz';

export function cocktailShakerSort(a: TracedArray, t: Tracer): void {
  let start = 0;
  let end = a.size() - 1; // everything outside start..end is in its final position
  let passes = 0;
  while (start < end) {
    a.range('unsorted', start, end);
    let swapped = false;
    for (let j = start; j < end; j++) { // left to right: carry the largest value to the end
      if (a.less(j + 1, j)) {
        a.swap(j, j + 1);
        swapped = true;
      }
    }
    a.mark(end, 'done');
    end--;
    passes++;
    t.set('passes', passes);
    if (!swapped || start === end) {
      break;
    }

    a.range('unsorted', start, end);
    swapped = false;
    for (let j = end; j > start; j--) { // right to left: carry the smallest value to the start
      if (a.less(j, j - 1)) {
        a.swap(j - 1, j);
        swapped = true;
      }
    }
    a.mark(start, 'done');
    start++;
    passes++;
    t.set('passes', passes);
    if (!swapped) {
      break;
    }
  }
  a.range('unsorted', 0, -1);
  for (let i = start; i <= end; i++) { // no swap in the last pass: the rest is in order too
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  cocktailShakerSort(t.array('a', input.values), t);
}
