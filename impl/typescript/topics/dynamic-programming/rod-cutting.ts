// Rod cutting: cut a rod into pieces that sell for the most in total.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * price[k] is what a piece of length k sells for; price[0] is 0.
 *
 * Return the lengths of the pieces that earn the most from a rod of length price.size() - 1.
 */
export function rodCutting(price: TracedArray, t: Tracer): number[] {
  const n = price.size() - 1;
  const dp = t.array('dp', new Array<number>(n + 1).fill(0)); // dp[length]: the most a rod of that length can earn
  const cut = t.array('cut', new Array<number>(n + 1).fill(0)); // cut[length]: the piece to cut off first to earn it

  for (let length = 1; length <= n; length++) {
    dp.pointer('length', length);
    let best = -1;
    let bestPiece = 0;
    for (let piece = 1; piece <= length; piece++) {
      const sold = price.get(piece);
      const rest = dp.get(length - piece);
      if (sold + rest > best) {
        best = sold + rest;
        bestPiece = piece;
      }
    }
    dp.set(length, best);
    cut.set(length, bestPiece);
  }
  const revenue = dp.get(n);
  t.set('revenue', revenue);

  // Walk back: cut off the recorded first piece, then do the same with what is left.
  const pieces: number[] = [];
  let remaining = n;
  while (remaining > 0) {
    const piece = cut.get(remaining);
    cut.mark(remaining, 'path');
    pieces.push(piece);
    remaining -= piece;
  }
  return pieces;
}

export function run(input: { prices: number[] }, t: Tracer): void {
  rodCutting(t.array('price', [0, ...input.prices]), t);
}
