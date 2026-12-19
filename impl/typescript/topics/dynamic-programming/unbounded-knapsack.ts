// Unbounded knapsack: the most valuable load that fits, when every item can be taken as often as you like.
import type { TracedArray, Tracer } from '#algoviz';

/** Return the items, by index and with repeats, of a most valuable load whose total weight fits in capacity. */
export function unboundedKnapsack(weights: TracedArray, values: TracedArray, capacity: number, t: Tracer): number[] {
  const n = weights.size();
  const best = t.array('best', new Array<number>(capacity + 1).fill(0)); // best[c]: the most value that fits in capacity c

  for (let c = 1; c <= capacity; c++) {
    best.pointer('capacity', c);
    let top = 0; // leave the knapsack empty
    for (let k = 0; k < n; k++) {
      const weight = weights.get(k);
      if (weight <= c) {
        const rest = best.get(c - weight); // fill what is left after one copy of item k
        const value = values.get(k);
        if (rest + value > top) {
          top = rest + value;
        }
      }
    }
    best.set(c, top);
  }
  best.pointer('capacity', -1);
  t.set('best value', best.peek(capacity));

  // Walk back: at each capacity find an item whose copy, added to the best for what remains, gives the best.
  const taken: number[] = [];
  let c = capacity;
  while (c > 0) {
    let found = -1;
    for (let k = 0; k < n; k++) {
      const weight = weights.peek(k);
      if (weight <= c && best.peek(c - weight) + values.peek(k) === best.peek(c)) {
        found = k;
        break;
      }
    }
    if (found === -1) {
      break; // nothing fits in what is left
    }
    best.mark(c, 'path');
    weights.mark(found, 'path');
    values.mark(found, 'path');
    taken.push(found);
    c -= weights.peek(found);
  }
  if (c > 0) {
    t.set('left empty', c);
  }
  t.set('items', taken.map((k) => String(k)).join(', '));
  return taken;
}

export function run(input: { weights: number[]; values: number[]; capacity: number }, t: Tracer): void {
  const weights = t.array('weights', input.weights);
  const values = t.array('values', input.values);
  unboundedKnapsack(weights, values, input.capacity, t);
}
