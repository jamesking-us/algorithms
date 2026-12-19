// Boyer-Moore-Horspool: compare from the pattern's right end, and let one text character say how far to slide.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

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

/**
 * How far the pattern may slide when a given character of the text is under its last position.
 *
 * A character that occurs in the pattern, not counting the pattern's last position, slides
 * the pattern until its rightmost such occurrence is under that text character. Any other
 * character lets the pattern slide past it: the whole length.
 */
function shiftTable(pattern: TracedText, alphabet: string, t: Tracer): TracedGrid {
  const m = pattern.size();
  const shift = t.table('shift', ['shift'], [...alphabet, 'other']);
  for (let column = 0; column < alphabet.length + 1; column++) {
    shift.set(0, column, m);
  }
  for (let k = 0; k < m - 1; k++) {
    const ch = pattern.get(k);
    shift.set(0, columnOf(alphabet, ch), m - 1 - k); // a later occurrence overwrites an earlier one
  }
  return shift;
}

/** Every position of the text at which the pattern occurs. */
function findAll(text: TracedText, pattern: TracedText, alphabet: string, shift: TracedGrid, t: Tracer): number[] {
  const n = text.size();
  const m = pattern.size();
  const found: number[] = [];
  let start = 0;
  while (start + m <= n) {
    pattern.align(text, start);
    let k = m - 1;
    while (k >= 0 && text.equal(start + k, pattern, k)) { // right to left
      k--;
    }
    if (k < 0) {
      found.push(start);
      for (let i = start; i < start + m; i++) {
        text.mark(i, 'done');
      }
      t.set('matches', found.map((position) => String(position)).join(', '));
    }
    const last = text.get(start + m - 1); // the text character under the pattern's last position
    start += shift.get(0, columnOf(alphabet, last));
  }
  return found;
}

export function run(input: { text: string; pattern: string }, t: Tracer): void {
  const text = t.text('text', input.text);
  const pattern = t.text('pattern', input.pattern);
  const alphabet = distinctCharacters(pattern);
  const shift = shiftTable(pattern, alphabet, t);
  const found = findAll(text, pattern, alphabet, shift, t);
  if (found.length === 0) {
    t.note('The pattern does not occur in the text');
  }
}
