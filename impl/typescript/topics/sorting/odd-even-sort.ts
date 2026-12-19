// Odd-even transposition sort: phases that compare disjoint neighbouring pairs, alternately starting at 0 and at 1.
import type { TracedArray, Tracer } from '#algoviz';

export function oddEvenSort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  let quiet = 0; // phases in a row without a swap: after two, every neighbouring pair is in order
  for (let phase = 0; phase < n; phase++) { // n phases always suffice
    const first = phase % 2; // pairs (0,1), (2,3), ... then (1,2), (3,4), ...
    t.set('phase', phase + 1);
    t.set('pairs', first === 0 ? '(0,1), (2,3), ...' : '(1,2), (3,4), ...');
    let swapped = false;
    // The pairs of one phase share no position, so they could all be compared at the same time.
    for (let i = first; i < n - 1; i += 2) {
      if (a.less(i + 1, i)) {
        a.swap(i, i + 1);
        swapped = true;
      }
    }
    quiet = swapped ? 0 : quiet + 1;
    if (quiet === 2) {
      break;
    }
  }
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  oddEvenSort(t.array('a', input.values), t);
}
