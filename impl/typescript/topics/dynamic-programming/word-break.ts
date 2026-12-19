// Word break: can a string be split into dictionary words? Decide it for every prefix, shortest first.
import type { Tracer } from '#algoviz';

/** Return dictionary words that, written one after another, spell s, or null if no words do. */
export function wordBreak(s: string, words: string[], t: Tracer): string[] | null {
  const n = s.length;
  const text = t.text('text', s);
  // Row 0, column e: 1 if the first e characters split into words. Row k + 1: what words[k] says there.
  const dp = t.table('dp', ['split', ...words], ['', ...s]);
  dp.set(0, 0, 1); // the empty prefix needs no words

  for (let end = 1; end <= n; end++) {
    let splits = 0;
    for (const [k, word] of words.entries()) {
      const begin = end - word.length;
      if (begin < 0) {
        continue; // the word is longer than the prefix
      }
      text.range('word', begin, end - 1);
      if (s.slice(begin, end) === word) {
        const before = dp.get(0, begin); // can the text before this word be split?
        dp.set(k + 1, end, before);
        if (before === 1) {
          splits = 1;
        }
      }
    }
    dp.set(0, end, splits);
  }
  text.range('word', 1, 0);

  if (dp.value(0, n) === 0) {
    t.note('No split into dictionary words covers the whole text');
    return null;
  }

  // Walk back from the end: a 1 in a word's row says that word can end the split there.
  const sentence: string[] = [];
  let end = n;
  dp.mark(0, end, 'path');
  while (end > 0) {
    let k = 0;
    while (dp.value(k + 1, end) !== 1) {
      k++;
    }
    dp.mark(k + 1, end, 'path');
    const begin = end - words[k].length;
    text.range('word', begin, end - 1);
    sentence.push(words[k]);
    end = begin;
    dp.mark(0, end, 'path');
  }
  text.range('word', 1, 0);
  sentence.reverse();
  t.set('words', sentence.join(' '));
  return sentence;
}

export function run(input: { text: string; words: string[] }, t: Tracer): void {
  wordBreak(input.text, input.words, t);
}
