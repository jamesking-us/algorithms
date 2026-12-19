// Edit distance (Levenshtein): the fewest single-character edits that turn one string into another.
import type { Tracer } from '#algoviz';

const GAP = '-';

/**
 * Line a up with b using the fewest edits. Return both strings, padded with "-" at the gaps.
 *
 * A column holding two equal characters is a match and costs nothing. Two different
 * characters are a replacement, a gap under a character is a deletion, and a gap above a
 * character is an insertion.
 */
export function editDistance(a: string, b: string, t: Tracer): [string, string] {
  const dp = t.table('dp', ['', ...a], ['', ...b]);
  for (let i = 0; i <= a.length; i++) {
    dp.set(i, 0, i); // delete all i characters
  }
  for (let j = 1; j <= b.length; j++) {
    dp.set(0, j, j); // insert all j characters
  }

  for (let i = 1; i <= a.length; i++) {
    for (let j = 1; j <= b.length; j++) {
      if (a[i - 1] === b[j - 1]) {
        const diagonal = dp.get(i - 1, j - 1);
        dp.set(i, j, diagonal); // the characters match: no edit
      } else {
        const diagonal = dp.get(i - 1, j - 1); // replace
        const above = dp.get(i - 1, j); // delete
        const left = dp.get(i, j - 1); // insert
        dp.set(i, j, 1 + Math.min(diagonal, above, left));
      }
    }
  }
  t.set('distance', dp.value(a.length, b.length));

  // Walk back from the corner. Each step that costs an edit is on the path.
  const top: string[] = [];
  const bottom: string[] = [];
  let i = a.length;
  let j = b.length;
  while (i > 0 || j > 0) {
    if (i > 0 && j > 0 && a[i - 1] === b[j - 1]) {
      dp.mark(i, j, 'visited'); // match: keep the character
      top.push(a[i - 1]);
      bottom.push(b[j - 1]);
      i--;
      j--;
    } else if (i > 0 && j > 0 && dp.value(i, j) === dp.value(i - 1, j - 1) + 1) {
      dp.mark(i, j, 'path'); // replace a[i - 1] with b[j - 1]
      top.push(a[i - 1]);
      bottom.push(b[j - 1]);
      i--;
      j--;
    } else if (i > 0 && dp.value(i, j) === dp.value(i - 1, j) + 1) {
      dp.mark(i, j, 'path'); // delete a[i - 1]
      top.push(a[i - 1]);
      bottom.push(GAP);
      i--;
    } else {
      dp.mark(i, j, 'path'); // insert b[j - 1]
      top.push(GAP);
      bottom.push(b[j - 1]);
      j--;
    }
  }
  top.reverse();
  bottom.reverse();
  return [top.join(''), bottom.join('')];
}

export function run(input: { a: string; b: string }, t: Tracer): void {
  editDistance(input.a, input.b, t);
}
