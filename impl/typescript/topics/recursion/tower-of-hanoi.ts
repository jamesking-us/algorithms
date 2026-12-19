// Tower of Hanoi: move a tower of discs to another peg, one disc at a time, never onto a smaller disc.
import type { TracedPegs, Tracer } from '#algoviz';

const NAMES = ['A', 'B', 'C'];

/** Move the top `discs` discs from `source` to `target`, resting discs on `spare` along the way. */
export function hanoi(pegs: TracedPegs, t: Tracer, discs: number, source: number, target: number, spare: number): void {
  if (discs === 0) {
    return;
  }
  t.enter('hanoi', { discs, source: NAMES[source], target: NAMES[target] });
  // Clear the way: everything above the largest of these discs goes to the spare peg.
  hanoi(pegs, t, discs - 1, source, spare, target);
  pegs.move(source, target);
  // Bring the smaller discs back on top of it.
  hanoi(pegs, t, discs - 1, spare, target, source);
  t.exit();
}

export function run(input: { discs: number }, t: Tracer): void {
  const pegs = t.pegs('towers', NAMES, input.discs);
  hanoi(pegs, t, input.discs, 0, 2, 1);
}
