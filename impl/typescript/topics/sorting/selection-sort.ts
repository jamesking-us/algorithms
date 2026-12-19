// Selection sort: repeatedly move the smallest remaining value to the front.
import type { TracedArray, Tracer } from '#algoviz';

export function selectionSort(a: TracedArray): void {
  const n = a.size();
  for (let i = 0; i < n - 1; i++) {
    let smallest = i;
    a.pointer('smallest', smallest);
    for (let j = i + 1; j < n; j++) {
      if (a.less(j, smallest)) {
        smallest = j;
        a.pointer('smallest', smallest);
      }
    }
    a.swap(i, smallest);
    a.mark(i, 'done');
  }
  a.pointer('smallest', -1);
  if (n > 0) {
    a.mark(n - 1, 'done'); // the one value left is the largest
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  selectionSort(t.array('a', input.values));
}
