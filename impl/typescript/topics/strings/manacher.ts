// Manacher: the longest palindromic substring in linear time, by reusing the palindromes already found.
import type { Tracer } from '#algoviz';

const SEPARATOR = '#'; // any character will do: separators are only ever compared with separators

/**
 * The longest substring of the text that reads the same in both directions; the first, if several.
 *
 * The work is done on the text with a separator before, between and after its characters:
 * ABBA becomes #A#B#B#A#. There every palindrome has odd length and a single centre, on a
 * letter or on a separator, and its radius is the length of the palindrome in the text.
 */
function longestPalindrome(text: string, t: Tracer): string {
  const s = t.text('text', SEPARATOR + [...text].map((ch) => ch + SEPARATOR).join(''));
  const n = s.size();
  const radius = t.table('radius', ['radius'], [...s.toString()]);
  let centre = 0; // of the palindromes found so far, the one that reaches furthest right
  let right = 0; // is s[2 * centre - right .. right]
  let best = 0; // the centre with the largest radius
  for (let i = 0; i < n; i++) {
    s.pointer('i', i);
    let r = 0;
    if (i < right) {
      // Inside that palindrome, i is the mirror image of 2 * centre - i.
      const mirrored = radius.get(0, 2 * centre - i);
      if (mirrored < right - i) {
        radius.set(0, i, mirrored); // the mirrored palindrome fits inside: nothing to compare
        continue;
      }
      r = right - i; // it reaches the edge: at least this much, maybe more
    }
    while (i - r - 1 >= 0 && i + r + 1 < n && s.equal(i - r - 1, s, i + r + 1)) {
      r += 1;
    }
    radius.set(0, i, r);
    if (i + r > right) {
      centre = i;
      right = i + r;
      s.range('palindrome', centre - r, right);
      s.pointer('centre', centre);
    }
    if (r > radius.value(0, best)) {
      best = i;
    }
  }
  const length = radius.value(0, best);
  for (let k = best - length + 1; k < best + length; k += 2) { // the letters between the separators
    s.mark(k, 'path');
  }
  const start = Math.floor((best - length) / 2); // back from positions with separators to positions in the text
  const answer = text.slice(start, start + length);
  t.set('longest palindrome', answer);
  return answer;
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  longestPalindrome(input.text, t);
}
