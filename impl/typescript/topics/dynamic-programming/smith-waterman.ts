// Smith-Waterman: the best local alignment, the pair of stretches of two strings that line up best.
import type { Tracer } from '#algoviz';

const GAP = '-';

/** The score of a column that holds the characters x and y. */
function pair(x: string, y: string, match: number, mismatch: number): number {
  return x === y ? match : mismatch;
}

/**
 * Find a stretch of a and a stretch of b that line up for the highest score. Return both,
 * padded with "-" at the gaps; both are empty if no column scores above zero.
 *
 * A column of two equal characters scores `match` (positive), two different ones `mismatch`,
 * and a character against a gap scores `gap` (both negative).
 */
export function smithWaterman(a: string, b: string, match: number, mismatch: number, gap: number, t: Tracer): [string, string] {
  const n = a.length;
  const m = b.length;
  const score = t.table('score', ['', ...a], ['', ...b]);
  for (let i = 0; i <= n; i++) {
    score.set(i, 0, 0); // an alignment may start anywhere, so nothing comes before it
  }
  for (let j = 1; j <= m; j++) {
    score.set(0, j, 0);
  }

  let best = 0;
  let bestI = 0;
  let bestJ = 0;
  t.set('best', best); // an empty alignment scores zero
  for (let i = 1; i <= n; i++) {
    for (let j = 1; j <= m; j++) {
      const column = pair(a[i - 1], b[j - 1], match, mismatch);
      const diagonal = score.get(i - 1, j - 1);
      const above = score.get(i - 1, j);
      const left = score.get(i, j - 1);
      const here = Math.max(0, diagonal + column, above + gap, left + gap); // 0: start afresh after this cell
      score.set(i, j, here);
      if (here > best) {
        if (best > 0) {
          score.mark(bestI, bestJ, 'idle');
        }
        best = here;
        bestI = i;
        bestJ = j;
        score.mark(i, j, 'target');
        t.set('best', best);
      }
    }
  }

  // Walk back from the best cell until the score falls to zero: that is where the alignment starts.
  const top: string[] = [];
  const bottom: string[] = [];
  let i = bestI;
  let j = bestJ;
  while (score.value(i, j) > 0) {
    score.mark(i, j, 'path');
    const here = score.value(i, j);
    if (here === score.value(i - 1, j - 1) + pair(a[i - 1], b[j - 1], match, mismatch)) {
      top.push(a[i - 1]);
      bottom.push(b[j - 1]);
      i--;
      j--;
    } else if (here === score.value(i - 1, j) + gap) {
      top.push(a[i - 1]);
      bottom.push(GAP);
      i--;
    } else {
      top.push(GAP);
      bottom.push(b[j - 1]);
      j--;
    }
  }
  top.reverse();
  bottom.reverse();

  // Show the alignment, one stretch above the other.
  const upper = t.text('aligned a', top.join(''));
  const lower = t.text('aligned b', bottom.join(''));
  lower.align(upper, 0);
  for (let k = 0; k < top.length; k++) {
    if (top[k] === bottom[k]) {
      upper.mark(k, 'done');
      lower.mark(k, 'done');
    } else if (top[k] !== GAP && bottom[k] !== GAP) {
      upper.mark(k, 'rejected');
      lower.mark(k, 'rejected');
    }
  }
  return [top.join(''), bottom.join('')];
}

interface Input {
  a: string;
  b: string;
  match: number;
  mismatch: number;
  gap: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Match');
  t.legend('rejected', 'Mismatch');
  smithWaterman(input.a, input.b, input.match, input.mismatch, input.gap, t);
}
