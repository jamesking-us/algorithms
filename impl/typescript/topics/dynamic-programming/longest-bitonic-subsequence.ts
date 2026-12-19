// Longest bitonic subsequence: the longest run that rises and then falls, from two passes of LIS.
import type { TracedArray, Tracer } from '#algoviz';

/** Return the indices of a longest subsequence of a that strictly increases and then strictly decreases. */
export function longestBitonicSubsequence(a: TracedArray, t: Tracer): number[] {
  const n = a.size();
  const rising = t.array('rising', new Array<number>(n).fill(0)); // rising[i]: the longest increasing run that ends at a[i]
  const falling = t.array('falling', new Array<number>(n).fill(0)); // falling[i]: the longest decreasing run that starts at a[i]
  const before = new Array<number>(n).fill(-1); // the element before a[i] in its rising run, or -1
  const after = new Array<number>(n).fill(-1); // the element after a[i] in its falling run, or -1

  // From the left: the longest increasing subsequence ending at each element.
  for (let i = 0; i < n; i++) {
    a.pointer('i', i);
    let best = 1;
    for (let j = 0; j < i; j++) {
      if (a.less(j, i)) {
        const candidate = rising.get(j) + 1;
        if (candidate > best) {
          best = candidate;
          before[i] = j;
        }
      }
    }
    rising.set(i, best);
  }

  // From the right: the longest decreasing subsequence starting at each element.
  for (let i = n - 1; i >= 0; i--) {
    a.pointer('i', i);
    let best = 1;
    for (let j = i + 1; j < n; j++) {
      if (a.less(j, i)) {
        const candidate = falling.get(j) + 1;
        if (candidate > best) {
          best = candidate;
          after[i] = j;
        }
      }
    }
    falling.set(i, best);
  }
  a.pointer('i', -1);

  // Join them at every possible peak; the peak is counted in both, so subtract one.
  const total = t.array('bitonic', new Array<number>(n).fill(0));
  let peak = 0;
  for (let i = 0; i < n; i++) {
    const up = rising.get(i);
    const down = falling.get(i);
    total.set(i, up + down - 1);
    if (total.peek(i) > total.peek(peak)) {
      peak = i;
    }
  }
  total.mark(peak, 'done');
  a.mark(peak, 'pivot');
  t.set('longest', total.peek(peak));

  // Walk back down the rising side and forward down the falling side.
  const indices: number[] = [];
  let k = before[peak];
  while (k !== -1) {
    a.mark(k, 'path');
    indices.push(k);
    k = before[k];
  }
  indices.reverse();
  indices.push(peak);
  k = after[peak];
  while (k !== -1) {
    a.mark(k, 'path');
    indices.push(k);
    k = after[k];
  }
  return indices;
}

export function run(input: { values: number[] }, t: Tracer): void {
  longestBitonicSubsequence(t.array('a', input.values), t);
}
