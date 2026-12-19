// Patience sort: deal the values onto piles as in the card game, then merge the piles by their tops.
import type { TracedArray, TracedBuckets, Tracer } from '#algoviz';

export function patienceSort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  const piles = t.buckets('piles', n); // never more piles than values; the top of a pile is its last entry
  const count = deal(a, piles, t);
  merge(a, piles, count, t);
}

/** Put each value on the leftmost pile whose top is at least as large. Returns the number of piles. */
function deal(a: TracedArray, piles: TracedBuckets, t: Tracer): number {
  const n = a.size();
  let count = 0;
  const topFrom = new Array<number>(n).fill(-1); // for each pile, the position in a of the value now on top
  const before = new Array<number>(n).fill(-1); // for each position, the top of the pile to the left when its value was dealt
  t.note('Deal: each value goes on the leftmost pile whose top is at least as large, or starts a new pile');
  for (let i = 0; i < n; i++) {
    a.pointer('next', i);
    const value = a.get(i);
    // Every pile's top is smaller than the top of the pile to its right, so binary search finds the pile.
    let lo = 0;
    let hi = count;
    while (lo < hi) {
      const mid = Math.floor((lo + hi) / 2);
      const top = piles.key(mid, piles.size(mid) - 1);
      if (top < value) {
        lo = mid + 1;
      } else {
        hi = mid;
      }
    }
    piles.put(lo, value);
    a.mark(i, 'visited');
    before[i] = lo > 0 ? topFrom[lo - 1] : -1;
    topFrom[lo] = i;
    if (lo === count) {
      count++;
      t.set('pile count', count);
    }
  }
  a.pointer('next', -1);
  if (count > 0) {
    // Following "the top to the left" back from the last pile spells out an increasing subsequence.
    t.note(`Piles: ${count}, the length of the longest increasing subsequence; one is marked`);
    let i = topFrom[count - 1];
    while (i >= 0) {
      a.mark(i, 'path');
      i = before[i];
    }
  }
  return count;
}

/** Write the values back smallest first. Every pile is sorted with its smallest value on top. */
function merge(a: TracedArray, piles: TracedBuckets, count: number, t: Tracer): void {
  if (count === 0) {
    return;
  }
  t.note('Merge: the smallest value left is on top of some pile; a priority queue of the tops finds it');
  const tops = t.priorityQueue('pile tops'); // entries are piles, ordered by their tops
  for (let p = 0; p < count; p++) {
    const top = piles.key(p, piles.size(p) - 1);
    tops.push(p, top);
  }
  for (let k = 0; k < a.size(); k++) {
    const p = tops.pop();
    const size = piles.size(p);
    const value = piles.peekKey(p, size - 1);
    piles.remove(p, size - 1);
    a.set(k, value);
    a.mark(k, 'done');
    if (size > 1) {
      const top = piles.key(p, size - 2);
      tops.push(p, top);
    }
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  patienceSort(t.array('a', input.values), t);
}
