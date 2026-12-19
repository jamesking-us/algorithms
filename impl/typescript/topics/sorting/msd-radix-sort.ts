// MSD radix sort in base 10: split the values by leading digit, then sort each group by the next digit.
import type { TracedArray, Tracer } from '#algoviz';

const BASE = 10;

/** Sort a, whose values are integers in 0..largest. Shorter values have leading zeros. */
export function msdRadixSort(a: TracedArray, t: Tracer, largest: number): void {
  const count = t.array('count', new Array<number>(BASE).fill(0));
  const aux = t.array('aux', new Array<number>(a.size()).fill(0));
  let place = 1; // the place value of the leading digit of the largest value
  while (place <= Math.floor(largest / BASE)) {
    place *= BASE;
  }
  sort(a, count, aux, t, 0, a.size() - 1, place);
  a.range('group', 0, -1);
}

/** Sort a[lo..hi], whose values agree on every digit above `place`. */
function sort(a: TracedArray, count: TracedArray, aux: TracedArray, t: Tracer, lo: number, hi: number, place: number): void {
  if (lo > hi) {
    return;
  }
  a.range('group', lo, hi);
  if (lo === hi || place === 0) { // one value, or no digits left to tell them apart
    for (let i = lo; i <= hi; i++) {
      a.mark(i, 'done');
    }
    return;
  }
  t.enter('sort', { lo, hi, place });
  for (let i = lo; i <= hi; i++) { // count how many values have each digit
    const d = Math.floor(a.get(i) / place) % BASE;
    const seen = count.get(d);
    count.set(d, seen + 1);
  }
  const start = new Array<number>(BASE + 1).fill(0); // where each digit's block starts, counted from lo; start[BASE] is the end
  for (let d = 0; d < BASE; d++) { // turn each count into the position where that digit's block starts
    const occurrences = count.get(d);
    if (occurrences > 0) {
      count.set(d, start[d]);
    }
    start[d + 1] = start[d] + occurrences;
  }
  for (let i = lo; i <= hi; i++) { // place each value at the next free position of its digit's block
    const v = a.get(i);
    const d = Math.floor(v / place) % BASE;
    const position = count.get(d);
    aux.set(lo + position, v);
    count.set(d, position + 1);
  }
  for (let i = lo; i <= hi; i++) { // copy back
    const v = aux.get(i);
    a.set(i, v);
  }
  for (let d = 0; d < BASE; d++) { // clear the counts for the next call
    if (start[d + 1] > start[d]) {
      count.set(d, 0);
    }
  }
  for (let d = 0; d < BASE; d++) { // each block agrees on one more digit: sort it by the next one
    sort(a, count, aux, t, lo + start[d], lo + start[d + 1] - 1, Math.floor(place / BASE));
  }
  t.exit();
}

export function run(input: { values: number[] }, t: Tracer): void {
  const values = input.values;
  msdRadixSort(t.array('a', values), t, values.length > 0 ? Math.max(...values) : 0);
}
