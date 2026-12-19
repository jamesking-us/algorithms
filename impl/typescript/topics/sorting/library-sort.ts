// Library sort (gapped insertion sort): keep gaps between the shelved values, so an insertion rarely has to shift far.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

/**
 * Sort a, using a one-row shelf of 2n slots. After 1, 2, 4, 8, ... insertions the shelved values are
 * spread out again with a gap before each, so that later insertions find room nearby.
 */
export function librarySort(a: TracedArray, shelf: TracedGrid, t: Tracer): void {
  const n = a.size();
  const full = new Array<boolean>(shelf.cols()).fill(false); // which slots of the shelf hold a value
  let end = 0; // slots from `end` on are all empty
  let shifts = 0; // values moved one slot right to make room
  for (let i = 0; i < n; i++) {
    if (i > 0 && (i & (i - 1)) === 0) {
      end = rebalance(shelf, t, full, i);
    }
    a.pointer('next', i);
    const x = a.get(i);
    t.set('inserting', x);
    const slot = search(shelf, t, full, end, x);
    const moved = place(shelf, full, slot, x);
    if (moved > 0) {
      shifts += moved;
      t.set('shifts', shifts);
    }
    end = Math.max(end, slot + 1);
    while (end < shelf.cols() && full[end]) {
      end++;
    }
    a.mark(i, 'visited');
  }
  a.pointer('next', -1);
  t.set('inserting', null);
  // Take the values off the shelf in order, skipping the gaps.
  t.note('Take the values off the shelf from left to right, skipping the gaps');
  let k = 0;
  for (let s = 0; s < shelf.cols(); s++) {
    if (full[s]) {
      const value = shelf.get(0, s);
      a.set(k, value);
      a.mark(k, 'done');
      k++;
    }
  }
}

/**
 * Spread the `count` shelved values over the first 2 * count slots: value r goes to slot 2r + 1.
 *
 * No value ever sits to the right of its new slot, so moving them from the right end leftwards never
 * overwrites a value that has not moved yet. Returns the new end of the used part.
 */
function rebalance(shelf: TracedGrid, t: Tracer, full: boolean[], count: number): number {
  t.note(`Shelved so far: ${count}. Spread the shelf out, with a gap before each value`);
  const slots: number[] = [];
  for (let s = 0; s < full.length; s++) {
    if (full[s]) {
      slots.push(s);
    }
  }
  for (let r = count - 1; r >= 0; r--) {
    const old = slots[r];
    const next = 2 * r + 1;
    if (old !== next) {
      const value = shelf.get(0, old);
      shelf.clear(0, old);
      full[old] = false;
      shelf.set(0, next, value);
      full[next] = true;
    }
  }
  return 2 * count;
}

/**
 * Binary search the gapped shelf[0..end-1] for the slot that x goes in, after any equal values.
 *
 * Every value left of `lo` is at most x and every value from `hi` on is larger. A probe that lands in a
 * gap walks right to the nearest value; if there is none before `hi`, the gaps can all be skipped.
 */
function search(shelf: TracedGrid, t: Tracer, full: boolean[], end: number, x: number): number {
  let lo = 0;
  let hi = end;
  while (lo < hi) {
    t.set('search', `slots ${lo} to ${hi - 1}`);
    const mid = lo + Math.floor((hi - lo) / 2);
    let probe = mid;
    while (probe < hi && !full[probe]) {
      shelf.get(0, probe); // an empty slot: look one further right
      probe++;
    }
    if (probe === hi) {
      hi = mid; // only gaps from mid to hi
    } else if (shelf.get(0, probe) <= x) {
      lo = probe + 1;
    } else {
      hi = mid;
    }
  }
  t.set('search', null);
  return lo;
}

/**
 * Put x into the gap at `slot`, or just before it; if both are taken, shift the run that starts at
 * `slot` one place right, into the first gap after it. Returns the number of values shifted.
 */
function place(shelf: TracedGrid, full: boolean[], slot: number, x: number): number {
  if (!full[slot]) {
    shelf.set(0, slot, x);
    full[slot] = true;
    return 0;
  }
  if (slot > 0 && !full[slot - 1]) {
    shelf.set(0, slot - 1, x);
    full[slot - 1] = true;
    return 0;
  }
  let gap = slot;
  while (full[gap]) {
    gap++;
  }
  for (let s = gap; s > slot; s--) {
    const moved = shelf.get(0, s - 1);
    shelf.set(0, s, moved);
  }
  full[gap] = true;
  shelf.set(0, slot, x);
  return gap - slot;
}

export function run(input: { values: number[] }, t: Tracer): void {
  const values = input.values;
  const a = t.array('a', values);
  const shelf = t.table('shelf', ['shelf'], Array.from({ length: 2 * values.length }, (_, s) => String(s)));
  librarySort(a, shelf, t);
}
