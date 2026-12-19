// Longest common substring: the longest run of characters that appears, unbroken, in both strings.
import type { Tracer } from '#algoviz';

/** Return a longest string that is a substring of both a and b; the first found if several tie. */
export function longestCommonSubstring(a: string, b: string, t: Tracer): string {
  const dp = t.table('dp', ['', ...a], ['', ...b]); // dp[i][j]: the longest common run ending at a[i-1] and b[j-1]
  for (let i = 0; i <= a.length; i++) {
    dp.set(i, 0, 0); // an empty prefix ends no run
  }
  for (let j = 1; j <= b.length; j++) {
    dp.set(0, j, 0);
  }

  let best = 0;
  let bestI = 0;
  let bestJ = 0;
  for (let i = 1; i <= a.length; i++) {
    for (let j = 1; j <= b.length; j++) {
      if (a[i - 1] === b[j - 1]) {
        const diagonal = dp.get(i - 1, j - 1);
        dp.set(i, j, diagonal + 1); // the run ending one step back grows by this character
        if (diagonal + 1 > best) {
          if (best > 0) {
            dp.mark(bestI, bestJ, 'idle');
          }
          best = diagonal + 1;
          bestI = i;
          bestJ = j;
          dp.mark(i, j, 'target');
          t.set('longest', best);
        }
      } else {
        dp.set(i, j, 0); // a mismatch breaks every run here
      }
    }
  }

  if (best === 0) {
    t.note('The strings share no character, so the longest common substring is empty');
  }
  // The run is the diagonal that ends at the best cell.
  for (let k = 0; k < best; k++) {
    dp.mark(bestI - k, bestJ - k, 'path');
  }
  const answer = a.slice(bestI - best, bestI);
  t.set('answer', answer);
  return answer;
}

export function run(input: { a: string; b: string }, t: Tracer): void {
  longestCommonSubstring(input.a, input.b, t);
}
