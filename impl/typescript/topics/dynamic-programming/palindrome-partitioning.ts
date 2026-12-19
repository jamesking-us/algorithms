// Palindrome partitioning: cut a string into the fewest pieces that each read the same both ways.
import type { Tracer } from '#algoviz';

/** Return the pieces of a split of s into palindromes that uses the fewest cuts. */
export function palindromePartitioning(s: string, t: Tracer): string[] {
  const n = s.length;
  const text = t.text('text', s);
  const palindrome = t.table('palindrome', [...s], [...s]); // palindrome[i][j]: 1 if s[i..j] is a palindrome
  const cuts = t.table('cuts', ['fewest'], [...s]); // cuts[j]: the fewest cuts that split s[0..j] into palindromes
  const start = new Array<number>(n).fill(0); // where the last piece of that best split begins

  // A substring is a palindrome when its ends match and what lies between them is one.
  for (let length = 1; length <= n; length++) {
    for (let i = 0; i < n - length + 1; i++) {
      const j = i + length - 1;
      if (!text.equal(i, text, j)) {
        palindrome.set(i, j, 0);
      } else if (length <= 2) {
        palindrome.set(i, j, 1); // nothing lies between the ends
      } else {
        const inside = palindrome.get(i + 1, j - 1);
        palindrome.set(i, j, inside);
      }
    }
  }

  // The last piece of a split of s[0..j] is some palindrome s[i..j]; before it comes a shorter prefix.
  for (let j = 0; j < n; j++) {
    text.range('piece', 0, j);
    const whole = palindrome.get(0, j);
    if (whole === 1) {
      cuts.set(0, j, 0); // the whole prefix is a palindrome: no cut needed
      continue;
    }
    let best = -1;
    for (let i = 1; i <= j; i++) {
      text.range('piece', i, j);
      if (palindrome.get(i, j) === 1) {
        const before = cuts.get(0, i - 1);
        if (best === -1 || before + 1 < best) {
          best = before + 1;
          start[j] = i;
        }
      }
    }
    cuts.set(0, j, best);
  }
  text.range('piece', 1, 0);
  if (n === 0) {
    return [];
  }
  t.set('fewest cuts', cuts.value(0, n - 1));

  // Walk back: each step takes off the last piece of the best split.
  const pieces: string[] = [];
  let j = n - 1;
  while (j >= 0) {
    const i = start[j];
    cuts.mark(0, j, 'path');
    palindrome.mark(i, j, 'path');
    pieces.push(s.slice(i, j + 1));
    j = i - 1;
  }
  pieces.reverse();
  t.set('pieces', pieces.join(' | '));
  return pieces;
}

export function run(input: { text: string }, t: Tracer): void {
  palindromePartitioning(input.text, t);
}
