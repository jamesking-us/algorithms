// Strand sort: pull an increasing strand out of the input, merge it into the output, and repeat.
import type { TracedArray, Tracer } from '#algoviz';

/** Sort a. Values not yet pulled stay packed at the front of a; the sorted output grows at its back. */
export function strandSort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  const strand = t.array('strand', new Array<number>(n).fill(0));
  strand.extent(0, n);
  let remaining = n; // a[0..remaining-1] is still unsorted
  let sortedFrom = n; // a[sortedFrom..n-1] is sorted
  let strands = 0;
  t.note('Pull an increasing strand out of the unsorted front of a, then merge it into the sorted back');
  while (remaining > 0) {
    strands++;
    t.set('strands', strands);
    const length = pullStrand(a, strand, remaining);
    remaining -= length;
    merge(a, strand, length, sortedFrom);
    sortedFrom -= length;
  }
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
  a.range('sorted', 0, -1);
}

/**
 * Move an increasing strand out of a[0..remaining-1] into `strand`: the first value, then every
 * value at least as large as the last one taken. The rest close up at the front. Returns its length.
 */
function pullStrand(a: TracedArray, strand: TracedArray, remaining: number): number {
  a.pointer('read', 0);
  const first = a.get(0);
  strand.set(0, first);
  let length = 1;
  let last = first;
  let keep = 0; // values that stay are packed into a[0..keep-1]
  for (let i = 1; i < remaining; i++) {
    a.pointer('read', i);
    const value = a.get(i);
    if (value >= last) {
      strand.set(length, value);
      length++;
      last = value;
    } else {
      if (keep !== i) {
        a.set(keep, value);
      }
      keep++;
    }
  }
  a.pointer('read', -1);
  a.range('unsorted', 0, keep - 1);
  return length;
}

/**
 * Merge the strand with the sorted a[sortedFrom..n-1] into a[sortedFrom-length..n-1], front to back.
 * The slots just before the sorted part are free: exactly `length` values left the unsorted part.
 */
function merge(a: TracedArray, strand: TracedArray, length: number, sortedFrom: number): void {
  const n = a.size();
  let k = sortedFrom - length; // next slot to fill
  let i = sortedFrom; // next sorted value
  let j = 0; // next strand value
  a.range('sorted', k, n - 1);
  while (j < length) { // once the strand is used up, the rest of the sorted part is already in place
    let take = strand.get(j);
    if (i < n) {
      const here = a.get(i);
      if (here <= take) {
        take = here;
        i++;
      } else {
        j++;
      }
    } else {
      j++;
    }
    a.set(k, take);
    k++;
  }
  strand.extent(0, strand.size());
}

export function run(input: { values: number[] }, t: Tracer): void {
  strandSort(t.array('a', input.values), t);
}
