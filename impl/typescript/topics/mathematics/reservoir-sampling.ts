// Reservoir sampling: keep a fair random sample of k items from a stream whose length is not known in advance.
import { Prng, type TracedArray, type Tracer } from '#algoviz';

/** Return k items of the stream, read once from front to back, every item equally likely to be among them. */
function reservoirSample(stream: TracedArray, k: number, prng: Prng, t: Tracer): number[] {
  const reservoir = t.array('reservoir', new Array<number>(k).fill(0));
  const keptFrom: number[] = new Array<number>(k).fill(-1); // where in the stream each kept item came from, to colour the picture
  for (let i = 0; i < stream.size(); i++) {
    stream.pointer('item', i);
    const item = stream.get(i);
    let slot: number;
    if (i < k) {
      slot = i; // the first k items fill the reservoir
    } else {
      slot = prng.nextInt(i + 1); // one of i + 1 positions: k of them are in the reservoir
      t.set('random position', slot);
    }
    if (slot < k) {
      if (keptFrom[slot] >= 0) {
        stream.mark(keptFrom[slot], 'rejected'); // the item that was there leaves the sample
      }
      reservoir.set(slot, item);
      keptFrom[slot] = i;
      stream.mark(i, 'path');
    } else {
      stream.mark(i, 'rejected');
    }
  }
  stream.pointer('item', -1);
  return reservoir.toArray().slice(0, Math.min(k, stream.size()));
}

interface Input {
  stream: number[];
  k: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  reservoirSample(t.array('stream', input.stream), input.k, new Prng(input.seed), t);
}
