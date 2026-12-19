// LSD radix sort in base 10: a stable counting sort on each digit, least significant first.
import type { TracedArray, Tracer } from '#algoviz';

const BASE = 10;

/** Sort a, whose values must all be integers in 0..largest. */
export function radixSort(a: TracedArray, t: Tracer, largest: number): void {
  const count = t.array('count', new Array<number>(BASE).fill(0));
  const output = t.array('output', new Array<number>(a.size()).fill(0));
  let place = 1; // 1 selects the ones digit, 10 the tens, 100 the hundreds, ...
  while (place <= largest) {
    t.set('place', place);
    sortByDigit(a, count, output, place);
    place *= BASE;
  }
  for (let i = 0; i < a.size(); i++) {
    a.mark(i, 'done');
  }
}

/** Reorder a by one decimal digit, keeping values with the same digit in their current order. */
function sortByDigit(a: TracedArray, count: TracedArray, output: TracedArray, place: number): void {
  const n = a.size();
  for (let i = 0; i < n; i++) { // count how many values have each digit
    const d = Math.floor(a.get(i) / place) % BASE;
    count.set(d, count.get(d) + 1);
  }
  let start = 0;
  for (let d = 0; d < BASE; d++) { // turn each count into the position where that digit's block starts
    const occurrences = count.get(d);
    count.set(d, start);
    start += occurrences;
  }
  for (let i = 0; i < n; i++) { // place each value at the next free position of its digit's block
    const v = a.get(i);
    const d = Math.floor(v / place) % BASE;
    const position = count.get(d);
    output.set(position, v);
    output.mark(position, 'visited');
    count.set(d, position + 1);
  }
  for (let i = 0; i < n; i++) { // copy back
    a.set(i, output.get(i));
    output.mark(i, 'idle');
  }
  for (let d = 0; d < BASE; d++) { // clear the counts for the next digit
    count.set(d, 0);
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  const values = input.values;
  radixSort(t.array('a', values), t, values.length > 0 ? Math.max(...values) : 0);
}
