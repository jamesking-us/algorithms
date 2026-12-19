// Fractional knapsack: fill a knapsack with the most value when items can be cut, by taking the best value per weight first.
import type { Tracer } from '#algoviz';

const WEIGHT = 0; // the columns of the table
const VALUE = 1;
const TAKEN = 2;

/** Items are named A, B, C, ... in input order. */
function name(k: number): string {
  return String.fromCharCode('A'.charCodeAt(0) + k);
}

/**
 * Return [taken, total]: the weight taken of each item, and the value of what was taken.
 *
 * Weights are positive.
 */
export function fractionalKnapsack(weights: number[], values: number[], capacity: number, t: Tracer): [number[], number] {
  const n = weights.length;

  function richerFirst(i: number, j: number): number {
    // Negative when item i is worth more per unit of weight: values[i] / weights[i] > values[j] / weights[j].
    // Multiplying both sides by the two weights compares the same thing with nothing rounded.
    return values[j] * weights[i] - values[i] * weights[j];
  }

  const order = [...weights.keys()].sort(richerFirst); // best first; equal ratios stay in input order
  const table = t.table('items', order.map(name), ['w', 'v', 'take']);
  for (let row = 0; row < n; row++) {
    table.set(row, WEIGHT, weights[order[row]]);
    table.set(row, VALUE, values[order[row]]);
  }

  const taken = new Array<number>(n).fill(0);
  let total = 0.0;
  let room = capacity;
  t.set('room', room);
  for (let row = 0; row < n; row++) {
    const k = order[row];
    const weight = table.get(row, WEIGHT);
    const take = Math.min(weight, room);
    taken[k] = take;
    table.set(row, TAKEN, take);
    if (take === 0) {
      table.mark(row, TAKEN, 'rejected'); // the knapsack is already full
      continue;
    }
    table.mark(row, TAKEN, 'path');
    if (take < weight) {
      t.note(`Item ${name(k)} does not fit whole: take ${take} of its ${weight}, and the same share of its value`);
    }
    total += (values[k] * take) / weight;
    room -= take;
    t.set('room', room);
    t.set('total value', total);
  }
  return [taken, total];
}

export function run(input: { weights: number[]; values: number[]; capacity: number }, t: Tracer): void {
  fractionalKnapsack(input.weights, input.values, input.capacity, t);
}
