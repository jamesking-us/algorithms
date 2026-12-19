// Cycle sort: write every value straight into its final place, following the cycles of the permutation.
import type { TracedArray, Tracer } from '#algoviz';

export function cycleSort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  const item = t.array('item', [0]); // the value in hand, on its way to its place
  item.extent(0, 1); // empty for now
  let writes = 0; // writes into a
  t.set('writes', writes);
  for (let start = 0; start < n - 1; start++) {
    let value = a.get(start);
    let place = findPlace(a, start, value);
    if (place === start) {
      a.mark(start, 'done'); // already where it belongs
      continue;
    }
    item.set(0, value);
    a.mark(start, 'active'); // its slot is free until the cycle comes back round to it
    while (true) {
      let displaced = a.get(place);
      while (displaced === value) { // a copy is already there: step past it, so each copy gets a slot
        place++;
        a.pointer('place', place);
        displaced = a.get(place);
      }
      a.set(place, value);
      a.mark(place, 'done');
      writes++;
      t.set('writes', writes);
      if (place === start) {
        item.extent(0, 1); // the cycle is closed: nothing left in hand
        break;
      }
      value = displaced;
      item.set(0, value);
      place = findPlace(a, start, value);
    }
  }
  a.pointer('place', -1);
  if (n > 0) {
    a.mark(n - 1, 'done'); // the one value left is the largest
  }
}

/** The final position of `value`: `start` plus the number of smaller values after `start`. */
function findPlace(a: TracedArray, start: number, value: number): number {
  let place = start;
  for (let i = start + 1; i < a.size(); i++) {
    if (a.get(i) < value) {
      place++;
    }
  }
  a.pointer('place', place);
  return place;
}

export function run(input: { values: number[] }, t: Tracer): void {
  cycleSort(t.array('a', input.values), t);
}
