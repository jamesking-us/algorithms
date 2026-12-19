// Insertion sort: grow a sorted prefix by sinking each new value into place.
import type { TracedArray, Tracer } from '#algoviz';

export function insertionSort(a: TracedArray): void {
  const n = a.size();
  for (let i = 1; i < n; i++) {
    a.range('prefix', 0, i); // a[0..i-1] is sorted; a[i] joins it
    let j = i;
    while (j > 0 && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      j--;
    }
  }
  a.range('prefix', 0, -1);
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  insertionSort(t.array('a', input.values));
}
