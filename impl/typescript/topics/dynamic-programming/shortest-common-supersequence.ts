// Shortest common supersequence: the shortest string that contains two strings as subsequences.
import type { Tracer } from '#algoviz';

/**
 * Return a shortest string that has both a and b as subsequences.
 *
 * Characters the two share in a longest common subsequence are written once; every other
 * character is written on its own. So the answer is len(a) + len(b) - LCS characters long.
 */
export function shortestCommonSupersequence(a: string, b: string, t: Tracer): string {
  const n = a.length;
  const m = b.length;
  // lcs[i][j]: the longest common subsequence of the suffixes a[i:] and b[j:]. The last row and
  // column stand for an empty suffix.
  const lcs = t.table('lcs', [...a, ''], [...b, '']);
  for (let i = 0; i <= n; i++) {
    lcs.set(i, m, 0);
  }
  for (let j = 0; j < m; j++) {
    lcs.set(n, j, 0);
  }
  for (let i = n - 1; i >= 0; i--) {
    for (let j = m - 1; j >= 0; j--) {
      if (a[i] === b[j]) {
        const diagonal = lcs.get(i + 1, j + 1);
        lcs.set(i, j, diagonal + 1);
      } else {
        const below = lcs.get(i + 1, j);
        const right = lcs.get(i, j + 1);
        lcs.set(i, j, Math.max(below, right));
      }
    }
  }
  t.set('lcs', lcs.value(0, 0));

  // Walk forward from the top-left corner, writing the supersequence as we go.
  const first = t.text('a', a);
  const second = t.text('b', b);
  const out = t.text('result', '');
  let i = 0;
  let j = 0;
  while (i < n || j < m) {
    lcs.mark(i, j, 'path');
    if (i < n && j < m && a[i] === b[j]) {
      out.append(a[i]); // a shared character, written once for both
      out.mark(out.size() - 1, 'path');
      first.mark(i, 'path');
      second.mark(j, 'path');
      i++;
      j++;
    } else if (j === m || (i < n && lcs.value(i + 1, j) >= lcs.value(i, j + 1))) {
      out.append(a[i]); // a[i] is not in the common part that is left: write it alone
      first.mark(i, 'visited');
      i++;
    } else {
      out.append(b[j]);
      second.mark(j, 'visited');
      j++;
    }
  }
  lcs.mark(n, m, 'path');
  t.set('length', out.size());
  return out.toString();
}

export function run(input: { a: string; b: string }, t: Tracer): void {
  shortestCommonSupersequence(input.a, input.b, t);
}
