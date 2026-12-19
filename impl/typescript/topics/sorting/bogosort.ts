// Bogosort: shuffle the values at random until they happen to come out in order.
import { Prng, type TracedArray, type Tracer } from '#algoviz';

/** Shuffle a until it is sorted, giving up after maxShuffles shuffles. Returns whether it is sorted. */
export function bogosort(a: TracedArray, prng: Prng, t: Tracer, maxShuffles: number): boolean {
  let shuffles = 0;
  while (!isSorted(a)) {
    if (shuffles === maxShuffles) {
      t.note(`Still not sorted after ${maxShuffles} shuffles: giving up`);
      return false;
    }
    shuffle(a, prng);
    shuffles++;
    t.set('shuffles', shuffles);
  }
  for (let i = 0; i < a.size(); i++) {
    a.mark(i, 'done');
  }
  return true;
}

/** Is every value at most the one after it? Stops at the first pair out of order. */
function isSorted(a: TracedArray): boolean {
  for (let i = 0; i < a.size() - 1; i++) {
    if (a.less(i + 1, i)) {
      return false;
    }
  }
  return true;
}

/** Fisher-Yates, so every order is equally likely: position i swaps with a random position up to i. */
function shuffle(a: TracedArray, prng: Prng): void {
  for (let i = a.size() - 1; i > 0; i--) {
    const j = prng.nextInt(i + 1);
    if (j !== i) {
      a.swap(i, j);
    }
  }
}

interface Input {
  values: number[];
  seed: number;
  max_shuffles: number;
}

export function run(input: Input, t: Tracer): void {
  bogosort(t.array('a', input.values), new Prng(input.seed), t, input.max_shuffles);
}
