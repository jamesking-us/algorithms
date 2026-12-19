// Naive pattern matching: try the pattern at every position of the text, one after another.
import type { TracedText, Tracer } from '#algoviz';

/** Every position of the text at which the pattern occurs. */
export function findAll(text: TracedText, pattern: TracedText, t: Tracer): number[] {
  const n = text.size();
  const m = pattern.size();
  const found: number[] = [];
  for (let start = 0; start < n - m + 1; start++) {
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
