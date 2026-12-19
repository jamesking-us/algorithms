// Meet in the middle: subset sum by listing the sums of each half and matching them up.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Fill sums with the sum of every subset of values[lo .. hi - 1], in no particular order.
 *
 * Entry `mask` is the subset that holds values[lo + k] exactly when bit k of mask is set.
 */
function subsetSums(values: TracedArray, lo: number, hi: number, sums: TracedArray): void {
  sums.set(0, 0);
  let size = 1;
  for (let k = 0; k < hi - lo; k++) {
    values.pointer('item', lo + k);
    const value = values.get(lo + k);
    for (let mask = 0; mask < size; mask++) { // every subset so far, now with the item added
      const total = sums.get(mask);
      sums.set(size + mask, total + value);
    }
    size *= 2;
  }
  values.pointer('item', -1);
}

/**
 * Fill sums with the sum of every subset of values[lo .. hi - 1], in increasing order.
 *
 * masks[j] becomes the subset whose sum ends up at j: bit k is set when it holds values[lo + k].
 */
function sortedSubsetSums(values: TracedArray, lo: number, hi: number, sums: TracedArray, masks: number[]): void {
  sums.set(0, 0);
  masks[0] = 0;
  let size = 1;
  for (let k = 0; k < hi - lo; k++) {
    values.pointer('item', lo + k);
    const value = values.get(lo + k);
    // The old sums, and the old sums plus the item, are two sorted lists. Merge them from
    // the back, so that no old sum is overwritten before it is read.
    let i = size - 1;
    let j = size - 1;
    for (let out = 2 * size - 1; out > -1; out--) {
      if (j < 0) {
        break; // the old sums that are left are already in place
      }
      const withItem = sums.get(j) + value;
      if (i >= 0) {
        const without = sums.get(i);
        if (without > withItem) {
          sums.set(out, without);
          masks[out] = masks[i];
          i -= 1;
          continue;
        }
      }
      sums.set(out, withItem);
      masks[out] = masks[j] | (1 << k);
      j -= 1;
    }
    size *= 2;
  }
  values.pointer('item', -1);
}

/** Binary search the sorted sums for need; return its index or -1. */
function find(sums: TracedArray, need: number): number {
  let lo = 0;
  let hi = sums.size() - 1;
  while (lo <= hi) {
    const mid = lo + Math.floor((hi - lo) / 2);
    sums.pointer('mid', mid);
    const value = sums.get(mid);
    if (value === need) {
      return mid;
    }
    if (value < need) {
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }
  sums.pointer('mid', -1);
  return -1;
}

/** The indices that a subset mask of the half starting at lo picks. */
function chosen(lo: number, mask: number): number[] {
  const picked: number[] = [];
  let k = 0;
  while (mask > 0) {
    if (mask % 2 === 1) {
      picked.push(lo + k);
    }
    mask = Math.floor(mask / 2);
    k += 1;
  }
  return picked;
}

/** Is there a subset of values that adds up to target? */
export function subsetSum(values: TracedArray, t: Tracer, target: number): boolean {
  t.set('target', target);
  const n = values.size();
  const half = Math.floor(n / 2);
  values.range('left half', 0, half - 1);
  values.range('right half', half, n - 1);
  t.set('brute force sums', 2 ** n);
  t.set('sums listed', 2 ** half + 2 ** (n - half));

  const left = t.array('left sums', new Array<number>(2 ** half).fill(0));
  subsetSums(values, 0, half, left);
  const right = t.array('right sums', new Array<number>(2 ** (n - half)).fill(0));
  const rightSubsets = new Array<number>(right.size()).fill(0);
  sortedSubsetSums(values, half, n, right, rightSubsets);

  // For each left sum, the right half must supply exactly what is missing.
  for (let i = 0; i < left.size(); i++) {
    left.pointer('i', i);
    const need = target - left.get(i);
    t.set('need', need);
    const j = find(right, need);
    if (j >= 0) {
      left.mark(i, 'path');
      right.mark(j, 'path');
      const picked = [...chosen(0, i), ...chosen(half, rightSubsets[j])];
      for (const index of picked) {
        values.mark(index, 'path');
      }
      t.set('subset', picked.length > 0 ? picked.map((index) => String(values.peek(index))).join(' + ') : 'empty');
      return true;
    }
    left.mark(i, 'rejected');
  }
  left.pointer('i', -1);
  t.note('No left sum has its partner on the right: no subset adds up to the target');
  return false;
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  subsetSum(t.array('values', input.values), t, input.target);
}
