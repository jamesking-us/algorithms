// Longest palindromic subsequence: fill a table of answers for every substring, shortest first.
import type { Tracer } from '#algoviz';

/** Return a longest subsequence of s that reads the same forwards and backwards. */
export function longestPalindromicSubsequence(s: string, t: Tracer): string {
  const n = s.length;
  const text = t.text('text', s);
  const dp = t.table('dp', [...s], [...s]); // dp[i][j]: the longest palindromic subsequence of s[i..j]
  for (let i = 0; i < n; i++) {
    dp.set(i, i, 1); // one character is a palindrome on its own
  }

  for (let length = 2; length <= n; length++) {
    t.set('length', length);
    for (let i = 0; i < n - length + 1; i++) {
      const j = i + length - 1;
      text.range('window', i, j);
      if (text.equal(i, text, j)) {
        if (length === 2) {
          dp.set(i, j, 2); // two equal characters with nothing between them
        } else {
          const inside = dp.get(i + 1, j - 1);
          dp.set(i, j, inside + 2); // the two ends wrap the best palindrome inside
        }
      } else {
        const below = dp.get(i + 1, j); // leave out the first character
        const left = dp.get(i, j - 1); // leave out the last character
        dp.set(i, j, Math.max(below, left));
      }
    }
  }
  text.range('window', 1, 0);
  if (n === 0) {
    return '';
  }
  t.set('longest', dp.value(0, n - 1));

  // Walk back from the top right corner: matching ends are kept, other characters dropped.
  const front: string[] = [];
  let middle = '';
  let i = 0;
  let j = n - 1;
  while (i <= j) {
    if (i === j) {
      dp.mark(i, j, 'path');
      text.mark(i, 'path');
      middle = s[i];
      break;
    }
    if (s[i] === s[j]) {
      dp.mark(i, j, 'path');
      text.mark(i, 'path');
      text.mark(j, 'path');
      front.push(s[i]);
      i++;
      j--;
    } else if (dp.value(i + 1, j) >= dp.value(i, j - 1)) {
      dp.mark(i, j, 'visited');
      text.mark(i, 'rejected');
      i++;
    } else {
      dp.mark(i, j, 'visited');
      text.mark(j, 'rejected');
      j--;
    }
  }
  const answer = front.join('') + middle + [...front].reverse().join('');
  t.set('answer', answer);
  return answer;
}

export function run(input: { text: string }, t: Tracer): void {
  longestPalindromicSubsequence(input.text, t);
}
