// Jump search: jump ahead in blocks of about the square root of n, then scan one block.
import type { TracedArray, Tracer } from '#algoviz';

/** The largest r with r * r <= n, counted up exactly so every language agrees. */
function integerSqrt(n: number): number {
  let r = 0;
  while ((r + 1) * (r + 1) <= n) {
    r++;
  }
  return r;
}

/** How many elements binary search would read to find target, untraced, for comparison. */
function binarySearchProbes(a: TracedArray, target: number): number {
  let lo = 0;
  let hi = a.size() - 1;
  let probes = 0;
  while (lo <= hi) {
    const mid = lo + Math.floor((hi - lo) / 2);
    probes++;
    if (a.peek(mid) === target) {
      break;
    }
    if (a.peek(mid) < target) {
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }
  return probes;
}

/** Return an index of target in the sorted array a, or -1 if it is absent. */
export function jumpSearch(a: TracedArray, t: Tracer, target: number): number {
  t.set('target', target);
  t.set('binary search probes', binarySearchProbes(a, target));
  const n = a.size();
  if (n === 0) {
    return -1;
  }
  const step = Math.max(integerSqrt(n), 1);
  t.set('step', step);
  let probes = 0;

  // Jump: look at the last element of each block until it is not less than the target.
  let start = 0;
  let end = Math.min(step, n);
  a.range('block', start, end - 1);
  a.pointer('jump', end - 1);
  probes++;
  t.set('probes', probes);
  while (a.get(end - 1) < target) {
    a.mark(end - 1, 'rejected'); // the whole block is smaller than the target
    start = end;
    if (start >= n) {
      a.pointer('jump', -1);
      a.range('block', 1, 0);
      t.note('Every block ends below the target: it is not in the array');
      return -1;
    }
    end = Math.min(start + step, n);
    a.range('block', start, end - 1);
    a.pointer('jump', end - 1);
    probes++;
    t.set('probes', probes);
  }
  a.pointer('jump', -1);

  // Scan: the target, if present, is in this block.
  for (let i = start; i < end; i++) {
    a.pointer('scan', i);
    probes++;
    t.set('probes', probes);
    const value = a.get(i);
    if (value === target) {
      a.mark(i, 'path');
      return i;
    }
    if (value > target) {
      break;
    }
    a.mark(i, 'rejected');
  }
  a.pointer('scan', -1);
  t.note("The scan passed the target's place: it is not in the array");
  return -1;
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  jumpSearch(t.array('a', input.values), t, input.target);
}
