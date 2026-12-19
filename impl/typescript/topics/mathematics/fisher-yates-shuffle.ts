// Fisher-Yates shuffle: put the values in a uniformly random order with one pass of swaps.
import { Prng, type TracedArray, type Tracer } from '#algoviz';

/** Shuffle the array in place so that every ordering is equally likely. */
function fisherYatesShuffle(a: TracedArray, prng: Prng): void {
  for (let i = a.size() - 1; i > 0; i--) {
    a.range('unshuffled part', 0, i);
    const j = prng.nextInt(i + 1); // any position of the unshuffled part, i itself included
    a.pointer('j', j);
    a.swap(i, j);
    a.mark(i, 'done');
  }
  a.range('unshuffled part', 0, -1);
  a.pointer('j', -1);
  if (a.size() > 0) {
    a.mark(0, 'done'); // the one value left has nowhere else to go
  }
}

interface Input {
  values: number[];
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  fisherYatesShuffle(t.array('a', input.values), new Prng(input.seed));
}
