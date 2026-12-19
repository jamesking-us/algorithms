// Clock page replacement: the frames form a circle with a hand. Each frame has a reference bit
// that a use sets; to find a victim the hand sweeps round, clearing set bits, and evicts the first
// page whose bit is already clear.
import type { Tracer } from '#algoviz';

/** The faults LRU takes on the same references, for comparison. Untraced. */
function lruFaults(references: number[], frameCount: number): number {
  const recent: number[] = []; // least recently used first
  let faults = 0;
  for (const page of references) {
    if (recent.includes(page)) {
      recent.splice(recent.indexOf(page), 1);
    } else {
      faults += 1;
      if (recent.length === frameCount) {
        recent.shift();
      }
    }
    recent.push(page);
  }
  return faults;
}

/** Serve every reference with the clock policy. Pages are numbered 0 to 9, so the
 * references can be shown as a string of digits. Return the number of faults. */
function clock(references: number[], frameCount: number, t: Tracer): number {
  const trace = t.text('references', references.map((page) => String(page)).join(''));
  const frames = t.array('frames', new Array<number>(frameCount).fill(0));
  const bits = t.array('reference bits', new Array<number>(frameCount).fill(0));
  frames.extent(0, frameCount); // every frame starts empty
  bits.extent(0, frameCount);
  let hand = 0;
  let loaded = 0;
  let faults = 0;
  frames.pointer('hand', hand);
  bits.pointer('hand', hand);
  for (let now = 0; now < references.length; now++) {
    trace.pointer('now', now);
    const page = Number(trace.get(now));
    let frame = -1;
    for (let f = 0; f < loaded; f++) {
      if (frames.peek(f) === page) {
        frame = f;
        break;
      }
    }
    if (frame >= 0) {
      bits.set(frame, 1); // a hit only sets the bit: no list to reorder, unlike LRU
      trace.mark(now, 'target');
      continue;
    }

    faults += 1;
    t.set('faults', faults);
    trace.mark(now, 'frontier');
    if (loaded < frameCount) {
      loaded += 1; // an empty frame is still free: the hand is on it
    } else {
      while (bits.get(hand) === 1) {
        bits.set(hand, 0); // a second chance: clear the bit and move on
        hand = (hand + 1) % frameCount;
        frames.pointer('hand', hand);
        bits.pointer('hand', hand);
      }
      t.note(`Evict page ${frames.peek(hand)}: its reference bit is clear`);
    }
    frames.set(hand, page);
    bits.set(hand, 1);
    hand = (hand + 1) % frameCount;
    frames.pointer('hand', hand);
    bits.pointer('hand', hand);
  }
  trace.pointer('now', -1);
  return faults;
}

interface Input {
  references: number[];
  frames: number;
}

export function run(input: Input, t: Tracer): void {
  const references = input.references;
  const frameCount = input.frames;
  t.set('LRU faults', lruFaults(references, frameCount));
  clock(references, frameCount, t);
}
