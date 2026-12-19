// Binary search on the answer: the smallest ship capacity that delivers every package in time.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Load packages in order, starting a new day whenever the next one would not fit.
 *
 * Return whether that takes at most `days` days. Every package must weigh at most `capacity`.
 */
function shipsInTime(weights: TracedArray, t: Tracer, capacity: number, days: number): boolean {
  t.enter('ships_in_time', { capacity });
  let day = 1;
  let load = 0;
  let first = 0;
  t.set('day', day);
  for (let i = 0; i < weights.size(); i++) {
    const weight = weights.get(i);
    if (load + weight > capacity) { // does not fit: it goes on the next day
      day += 1;
      load = 0;
      first = i;
      t.set('day', day);
      if (day > days) {
        weights.range('day', 1, 0);
        t.exit();
        return false;
      }
    }
    load += weight;
    weights.range('day', first, i);
  }
  weights.range('day', 1, 0);
  t.exit();
  return true;
}

/** Return the smallest capacity that ships every package, in order, within `days` days. */
export function leastCapacity(weights: TracedArray, t: Tracer, days: number): number {
  t.set('days', days);
  let lo = 0;
  let hi = 0;
  for (let i = 0; i < weights.size(); i++) {
    const weight = weights.peek(i);
    lo = Math.max(lo, weight); // a ship must carry the heaviest package
    hi += weight; // carrying everything at once always works
  }
  t.set('lo', lo);
  t.set('hi', hi);
  while (lo < hi) {
    const capacity = lo + Math.floor((hi - lo) / 2);
    if (shipsInTime(weights, t, capacity, days)) {
      hi = capacity; // works: the answer is this or smaller
      t.set('hi', hi);
    } else {
      lo = capacity + 1; // too small: so is everything below it
      t.set('lo', lo);
    }
  }
  t.set('day', null);
  t.set('answer', lo);
  return lo;
}

export function run(input: { weights: number[]; days: number }, t: Tracer): void {
  leastCapacity(t.array('weights', input.weights), t, input.days);
}
