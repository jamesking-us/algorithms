// Gnome sort: one position that steps forward past values in order and steps back after each swap.
import type { TracedArray, Tracer } from '#algoviz';

export function gnomeSort(a: TracedArray): void {
  const n = a.size();
  let pos = 0; // a[0..pos-1] is always sorted
  let furthest = 0; // the furthest the gnome has been: a[furthest] is the value joining the sorted part
  while (pos < n) {
    a.pointer('gnome', pos);
    if (pos > furthest) {
      furthest = pos;
      a.range('prefix', 0, furthest);
    }
    if (pos === 0 || !a.less(pos, pos - 1)) {
      pos++; // in order with its left neighbour: step forward
    } else {
      a.swap(pos - 1, pos);
      pos--; // out of order: swap, and step back to look at the value again
    }
  }
  a.pointer('gnome', -1);
  a.range('prefix', 0, -1);
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  gnomeSort(t.array('a', input.values));
}
