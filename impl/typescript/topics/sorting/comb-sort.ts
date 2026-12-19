// Comb sort: bubble sort over values a gap apart, the gap shrinking by a factor of 1.3 until it is 1.
import type { TracedArray, Tracer } from '#algoviz';

export function combSort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  let gap = n;
  let done = false;
  while (!done) {
    gap = Math.floor((gap * 10) / 13); // divide by 1.3, in integers so that every language agrees
    if (gap <= 1) {
      gap = 1;
      done = true; // with gap 1 this is bubble sort: a pass without a swap ends it
    }
    t.set('gap', gap);
    for (let i = 0; i < n - gap; i++) {
      if (a.less(i + gap, i)) {
        a.swap(i, i + gap);
        done = false;
      }
    }
  }
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  combSort(t.array('a', input.values), t);
}
