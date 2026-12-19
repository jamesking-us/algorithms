// Shellsort with Knuth's gap sequence (..., 40, 13, 4, 1).
import type { TracedArray, Tracer } from '#algoviz';

export function shellsort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  let gap = 1;
  while (gap < Math.floor(n / 3)) {
    gap = 3 * gap + 1; // 1, 4, 13, 40, ...
  }
  while (gap >= 1) {
    t.set('gap', gap);
    // Insertion sort, but comparing and swapping values `gap` positions apart.
    for (let i = gap; i < n; i++) {
      let j = i;
      while (j >= gap && a.less(j, j - gap)) {
        a.swap(j - gap, j);
        j -= gap;
      }
    }
    gap = Math.floor(gap / 3);
  }
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  shellsort(t.array('a', input.values), t);
}
