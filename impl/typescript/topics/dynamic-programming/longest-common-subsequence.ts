// Longest common subsequence: fill a table of answers for every pair of prefixes.
import type { Tracer } from '#algoviz';

/** Return a longest string that is a subsequence of both a and b. */
export function longestCommonSubsequence(a: string, b: string, t: Tracer): string {
  const dp = t.table('dp', ['', ...a], ['', ...b]);
  for (let i = 0; i <= a.length; i++) {
    dp.set(i, 0, 0); // an empty prefix shares nothing
  }
  for (let j = 1; j <= b.length; j++) {
    dp.set(0, j, 0);
  }

  for (let i = 1; i <= a.length; i++) {
    for (let j = 1; j <= b.length; j++) {
      if (a[i - 1] === b[j - 1]) {
        const diagonal = dp.get(i - 1, j - 1);
        dp.set(i, j, diagonal + 1);
      } else {
        const above = dp.get(i - 1, j);
        const left = dp.get(i, j - 1);
        dp.set(i, j, Math.max(above, left));
      }
    }
  }

  // Walk back from the corner to read off one answer.
  const result: string[] = [];
  let i = a.length;
  let j = b.length;
  while (i > 0 && j > 0) {
    if (a[i - 1] === b[j - 1]) {
      dp.mark(i, j, 'path');
      result.push(a[i - 1]);
      i--;
      j--;
    } else if (dp.value(i - 1, j) >= dp.value(i, j - 1)) {
      dp.mark(i, j, 'visited');
      i--;
    } else {
      dp.mark(i, j, 'visited');
      j--;
    }
  }
  result.reverse();
  const answer = result.join('');
  t.set('answer', answer);
  return answer;
}

export function run(input: { a: string; b: string }, t: Tracer): void {
  longestCommonSubsequence(input.a, input.b, t);
}
