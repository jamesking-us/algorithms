// Needleman-Wunsch: the best global alignment of two strings under match, mismatch and gap scores.
import type { Tracer } from '#algoviz';

const GAP = '-';

/** The score of a column that holds the characters x and y. */
function pair(x: string, y: string, match: number, mismatch: number): number {
  return x === y ? match : mismatch;
}

/**
 * Line up all of a with all of b for the highest score. Return both, padded with "-" at the gaps.
 *
 * A column of two equal characters scores `match`, two different ones `mismatch`, and a
 * character against a gap scores `gap` (usually negative).
 */
export function needlemanWunsch(a: string, b: string, match: number, mismatch: number, gap: number, t: Tracer): [string, string] {
  const n = a.length;
  const m = b.length;
  const score = t.table('score', ['', ...a], ['', ...b]);
  for (let i = 0; i <= n; i++) {
    score.set(i, 0, i * gap); // the first i characters of a, all against gaps
  }
  for (let j = 1; j <= m; j++) {
    score.set(0, j, j * gap);
  }

  for (let i = 1; i <= n; i++) {
    for (let j = 1; j <= m; j++) {
      const column = pair(a[i - 1], b[j - 1], match, mismatch);
      const diagonal = score.get(i - 1, j - 1); // a[i - 1] against b[j - 1]
      const above = score.get(i - 1, j); // a[i - 1] against a gap
      const left = score.get(i, j - 1); // b[j - 1] against a gap
      score.set(i, j, Math.max(diagonal + column, above + gap, left + gap));
    }
  }
  t.set('score', score.value(n, m));

  // Walk back from the corner, each time to a neighbour the score came from.
  const top: string[] = [];
  const bottom: string[] = [];
  let i = n;
  let j = m;
  score.mark(i, j, 'path');
  while (i > 0 || j > 0) {
    const here = score.value(i, j);
    if (i > 0 && j > 0 && here === score.value(i - 1, j - 1) + pair(a[i - 1], b[j - 1], match, mismatch)) {
      top.push(a[i - 1]);
      bottom.push(b[j - 1]);
      i--;
      j--;
    } else if (i > 0 && here === score.value(i - 1, j) + gap) {
      top.push(a[i - 1]);
      bottom.push(GAP);
      i--;
    } else {
      top.push(GAP);
      bottom.push(b[j - 1]);
      j--;
    }
    score.mark(i, j, 'path');
  }
  top.reverse();
  bottom.reverse();

  // Show the alignment, one string above the other.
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
  needlemanWunsch(input.a, input.b, input.match, input.mismatch, input.gap, t);
}
