// Sprague-Grundy theory for a subtraction game: a move takes one of a fixed set of amounts from a
// heap. The Grundy number of a heap is the mex (minimum excluded value) of the Grundy numbers one
// move away, and a sum of heaps is lost for the player to move exactly when the XOR of their Grundy
// numbers is 0.
import type { TracedArray, Tracer } from '#algoviz';

/** The Grundy number of every heap size from 0 to `largest`. Row n of the `reached` table
 * shows which Grundy numbers the moves from a heap of n reach, and by which move. */
function grundyNumbers(moves: number[], largest: number, t: Tracer): TracedArray {
  const grundy = t.array('grundy', new Array<number>(largest + 1).fill(0));
  // A heap has at most moves.length options, so its Grundy number is at most moves.length.
  const rowLabels: string[] = [];
  for (let n = 0; n <= largest; n++) {
    rowLabels.push(String(n));
  }
  const colLabels: string[] = [];
  for (let g = 0; g <= moves.length; g++) {
    colLabels.push(String(g));
  }
  const reached = t.table('reached', rowLabels, colLabels);
  for (let n = 0; n <= largest; n++) {
    grundy.pointer('n', n);
    const seen = new Array<boolean>(moves.length + 1).fill(false);
    for (const s of moves) {
      if (s <= n) {
        const g = grundy.get(n - s); // the heap left after taking s
        if (!seen[g]) {
          seen[g] = true;
          reached.setText(n, g, `-${s}`);
        }
      }
    }
    let mex = 0;
    while (seen[mex]) {
      mex += 1;
    }
    reached.mark(n, mex, 'target');
    grundy.set(n, mex);
    if (mex === 0) {
      grundy.mark(n, 'rejected'); // every move from here reaches a heap with Grundy number > 0
    }
  }
  grundy.pointer('n', -1);
  return grundy;
}

/** XOR the Grundy numbers of the heaps. If the XOR is not 0, make a move that brings it to 0
 * and return the heap it was made on; otherwise return -1: every move loses. */
function winningMove(moves: number[], heaps: TracedArray, grundy: TracedArray, t: Tracer): number {
  let total = 0;
  for (let i = 0; i < heaps.size(); i++) {
    const size = heaps.get(i);
    const g = grundy.get(size);
    total ^= g;
    t.set('XOR', total);
  }
  if (total === 0) {
    t.note('The XOR is 0: whatever the player to move does, the opponent can bring it back to 0. This is lost');
    return -1;
  }
  for (let i = 0; i < heaps.size(); i++) {
    const size = heaps.peek(i);
    const g = grundy.peek(size);
    const want = g ^ total; // the Grundy number this heap must have to make the XOR 0
    if (want < g) {
      // the mex property guarantees a move to every smaller Grundy number
      for (const s of moves) {
        if (s <= size && grundy.get(size - s) === want) {
          heaps.set(i, size - s);
          heaps.mark(i, 'path');
          t.set('XOR', 0);
          t.note(`Take ${s} from heap ${i}: its Grundy number goes from ${g} to ${want} and the XOR to 0`);
          return i;
        }
      }
    }
  }
  return -1; // unreachable when the XOR is not 0
}

interface Input {
  moves: number[];
  heaps: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Mex');
  t.legend('rejected', 'Lost for the mover');
  t.legend('path', 'Winning move');
  const moves = input.moves;
  const heaps = t.array('heaps', input.heaps);
  const grundy = grundyNumbers(moves, Math.max(...input.heaps), t);
  winningMove(moves, heaps, grundy, t);
}
