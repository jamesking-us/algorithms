// Longest increasing subsequence, the quadratic way: extend the best run that ends earlier.
import type { TracedArray, Tracer } from '#algoviz';

/** Return the indices of a longest strictly increasing subsequence of a. */
export function longestIncreasingSubsequence(a: TracedArray, t: Tracer): number[] {
  const n = a.size();
  const length = t.array('length', new Array<number>(n).fill(0)); // length[i]: the longest increasing run that ends at a[i]
  const previous = new Array<number>(n).fill(-1); // the element before a[i] in that run, or -1 if a[i] starts it
  let longest = 0;
  let last = -1;

  for (let i = 0; i < n; i++) {
    a.pointer('i', i);
    let best = 1; // a[i] on its own
    for (let j = 0; j < i; j++) {
      if (a.less(j, i)) {
        const candidate = length.get(j) + 1; // put a[i] after the best run ending at a[j]
        if (candidate > best) {
          best = candidate;
          previous[i] = j;
        }
      }
    }
    length.set(i, best);
    if (best > longest) {
      longest = best;
      last = i;
    }
  }
  t.set('longest', longest);

  // Walk back through the links from the end of the longest run.
  const indices: number[] = [];
  let k = last;
  while (k !== -1) {
    a.mark(k, 'path');
    indices.push(k);
    k = previous[k];
  }
  indices.reverse();
  return indices;
}

export function run(input: { values: number[] }, t: Tracer): void {
  longestIncreasingSubsequence(t.array('a', input.values), t);
}
