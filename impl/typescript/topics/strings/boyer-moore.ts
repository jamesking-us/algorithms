// Boyer-Moore: compare from the pattern's right end, then slide by the larger of two rules, bad character and good suffix.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

const SUFFIX = 0; // the rows of the good-suffix table: one column for each position of the pattern
const SHIFT = 1;

/** The characters of the pattern, each once, in order of first appearance. */
function distinctCharacters(pattern: TracedText): string {
  let seen = '';
  for (let k = 0; k < pattern.size(); k++) {
    if (!seen.includes(pattern.peek(k))) {
      seen += pattern.peek(k);
    }
  }
  return seen;
}

/** The table column for a character: its own, or the last one if the pattern does not contain it. */
function columnOf(alphabet: string, ch: string): number {
  const index = alphabet.indexOf(ch);
  return index >= 0 ? index : alphabet.length;
}

/** Where each character occurs last in the pattern; -1 for a character it does not contain. */
function badCharacterTable(pattern: TracedText, alphabet: string, t: Tracer): TracedGrid {
  const last = t.table('last', ['last'], [...alphabet, 'other']);
  last.set(0, alphabet.length, -1);
  for (let k = 0; k < pattern.size(); k++) {
    const ch = pattern.get(k);
    last.set(0, columnOf(alphabet, ch), k); // a later occurrence overwrites an earlier one
  }
  return last;
}

/**
 * How far the pattern may slide when the comparison fails at position j, after the part right of j matched.
 *
 * Row `suffix` holds, for each position i, the length of the longest stretch ending at i
 * that is also a suffix of the pattern. Row `shift` is worked out from it.
 */
function goodSuffixTable(pattern: TracedText, t: Tracer): TracedGrid {
  const m = pattern.size();
  const table = t.table('good suffix', ['suffix', 'shift'], [...pattern.toString()]);
  table.set(SUFFIX, m - 1, m);
  for (let i = m - 2; i >= 0; i--) {
    let length = 0; // compared directly; it can be done in linear time, as for the Z algorithm
    while (length <= i && pattern.equal(i - length, pattern, m - 1 - length)) {
      length += 1;
    }
    table.set(SUFFIX, i, length);
  }

  // No other copy of the matched part: slide until the longest prefix of the pattern that is
  // also a suffix of it (a border) lines up with the end of the matched part, or past it all.
  let j = 0;
  for (let border = m - 1; border >= 0; border--) {
    if (border === 0 || table.get(SUFFIX, border - 1) === border) {
      while (j < m - border) { // the matched part, m - 1 - j characters, is at least as long as the border
        table.set(SHIFT, j, m - border);
        j += 1;
      }
    }
  }

  // Another copy of the matched suffix ends at i: slide it under the text that matched.
  // Copies nearer the end come later and give smaller shifts, so they win.
  for (let i = 0; i < m - 1; i++) {
    const length = table.get(SUFFIX, i);
    table.set(SHIFT, m - 1 - length, m - 1 - i);
  }
  return table;
}

/** Every position of the text at which the pattern occurs. */
function findAll(
  text: TracedText, pattern: TracedText, alphabet: string, last: TracedGrid, good: TracedGrid, t: Tracer,
): number[] {
  const n = text.size();
  const m = pattern.size();
  const found: number[] = [];
  let start = 0;
  while (start + m <= n) {
    pattern.align(text, start);
    let j = m - 1;
    while (j >= 0 && text.equal(start + j, pattern, j)) { // right to left
      j -= 1;
    }
    if (j < 0) {
      found.push(start);
      for (let i = start; i < start + m; i++) {
        text.mark(i, 'done');
      }
      t.set('matches', found.map((position) => String(position)).join(', '));
      start += good.get(SHIFT, 0);
      continue;
    }
    // The text character that failed: line it up with its last occurrence in the pattern.
    const ch = text.get(start + j);
    const badShift = j - last.get(0, columnOf(alphabet, ch)); // zero or negative if that occurrence is to the right
    const goodShift = good.get(SHIFT, j);
    t.set('bad character', badShift);
    t.set('good suffix', goodShift);
    start += Math.max(badShift, goodShift);
  }
  return found;
}

interface Input {
  text: string;
  pattern: string;
}

export function run(input: Input, t: Tracer): void {
  const text = t.text('text', input.text);
  const pattern = t.text('pattern', input.pattern);
  const alphabet = distinctCharacters(pattern);
  const last = badCharacterTable(pattern, alphabet, t);
  const good = goodSuffixTable(pattern, t);
  const found = findAll(text, pattern, alphabet, last, good, t);
  if (found.length === 0) {
    t.note('The pattern does not occur in the text');
  }
}
