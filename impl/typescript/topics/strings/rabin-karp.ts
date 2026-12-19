// Rabin-Karp: compare one number per position, a rolling hash, and characters only when the numbers agree.
import type { TracedText, Tracer } from '#algoviz';

const BASE = 256; // a string is read as a number with one base-256 digit per character
const MODULUS = 101; // a small prime: the hashes stay readable, and now and then two strings share one

/** The first `length` characters, read as a number in base BASE, modulo MODULUS. */
function hashOf(s: TracedText, length: number): number {
  let value = 0;
  for (let k = 0; k < length; k++) {
    value = (value * BASE + s.get(k).charCodeAt(0)) % MODULUS;
  }
  return value;
}

/** Every position of the text at which the pattern occurs. */
export function findAll(text: TracedText, pattern: TracedText, t: Tracer): number[] {
  const n = text.size();
  const m = pattern.size();
  const found: number[] = [];
  if (m > n) {
    return found;
  }
  let high = 1; // the weight of a window's first character: BASE^(m-1) mod MODULUS
  for (let k = 0; k < m - 1; k++) {
    high = (high * BASE) % MODULUS;
  }
  const target = hashOf(pattern, m);
  t.set('pattern hash', target);
  let window = hashOf(text, m);
  let spurious = 0;
  for (let start = 0; start < n - m + 1; start++) {
    text.range('window', start, start + m - 1);
    t.set('window hash', window);
    if (window === target) {
      // Equal hashes only say that the strings may be equal: compare them.
      pattern.align(text, start);
      let matched = 0;
      while (matched < m && text.equal(start + matched, pattern, matched)) {
        matched++;
      }
      if (matched === m) {
        found.push(start);
        for (let i = start; i < start + m; i++) {
          text.mark(i, 'done');
        }
        t.set('matches', found.map((position) => String(position)).join(', '));
      } else {
        spurious++;
        t.set('spurious hits', spurious);
      }
    }
    if (start + m < n) {
      // Roll the hash: take out the character that leaves the window, bring in the next one.
      const leaving = text.get(start).charCodeAt(0);
      const entering = text.get(start + m).charCodeAt(0);
      window = (window + MODULUS - ((leaving * high) % MODULUS)) % MODULUS;
      window = (window * BASE + entering) % MODULUS;
    }
  }
  return found;
}

export function run(input: { text: string; pattern: string }, t: Tracer): void {
  const text = t.text('text', input.text);
  const pattern = t.text('pattern', input.pattern);
  const found = findAll(text, pattern, t);
  if (found.length === 0) {
    t.note('The pattern does not occur in the text');
  }
}
