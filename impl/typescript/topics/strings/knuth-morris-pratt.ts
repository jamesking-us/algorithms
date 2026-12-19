// Knuth-Morris-Pratt: find a pattern without ever moving backwards in the text.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

/**
 * For every prefix of the pattern, the length of its longest border.
 *
 * A border of a string is a proper prefix of it that is also a suffix of it: ABAB has the
 * border AB. Entry k of the table is about the prefix that ends at pattern[k].
 */
function failureFunction(pattern: TracedText, t: Tracer): TracedGrid {
  const m = pattern.size();
  const failure = t.table('failure', ['border'], [...pattern.toString()]);
  failure.set(0, 0, 0); // one character has no proper prefix
  let length = 0; // the border of pattern[0..k-1] that pattern[k] may extend
  let k = 1;
  while (k < m) {
    if (pattern.equal(k, pattern, length)) {
      length++;
      failure.set(0, k, length);
      k++;
      pattern.range('prefix', 0, length - 1);
      pattern.range('suffix', k - length, k - 1);
    } else if (length > 0) {
      length = failure.get(0, length - 1); // try the next shorter border
      pattern.range('prefix', 0, length - 1);
      pattern.range('suffix', k - length, k - 1);
    } else {
      failure.set(0, k, 0);
      k++;
    }
  }
  if (length > 0) {
    pattern.range('prefix', 0, -1);
    pattern.range('suffix', 0, -1);
  }
  return failure;
}

/** Every position of the text at which the pattern occurs. */
function findAll(text: TracedText, pattern: TracedText, failure: TracedGrid, t: Tracer): number[] {
  const n = text.size();
  const m = pattern.size();
  const found: number[] = [];
  let i = 0; // the next character of the text to look at; it never moves back
  let j = 0; // how many characters of the pattern match the text just before i
  text.pointer('i', i);
  pattern.pointer('j', j);
  while (n - i >= m - j) { // the rest of the pattern still fits in the rest of the text
    pattern.align(text, i - j);
    while (j < m && text.equal(i, pattern, j)) {
      i++;
      j++;
      text.pointer('i', i);
      pattern.pointer('j', j);
    }
    if (j === m) {
      found.push(i - m);
      for (let position = i - m; position < i; position++) {
        text.mark(position, 'done');
      }
      t.set('matches', found.map((position) => String(position)).join(', '));
    }
    if (j > 0) {
      j = failure.get(0, j - 1); // what matched ends with a border: keep that much
      pattern.pointer('j', j);
    } else {
      i++; // not even the first character matched
      text.pointer('i', i);
    }
  }
  return found;
}

export function run(input: { text: string; pattern: string }, t: Tracer): void {
  const text = t.text('text', input.text);
  const pattern = t.text('pattern', input.pattern);
  const failure = failureFunction(pattern, t);
  const found = findAll(text, pattern, failure, t);
  if (found.length === 0) {
    t.note('The pattern does not occur in the text');
  }
}
