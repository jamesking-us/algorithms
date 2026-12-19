// Wildcard matching: does a pattern with ? (any one character) and * (any run of characters) match the whole text?
//
// Two ways: a table of every prefix of the pattern against every prefix of the text, or one pass
// with two pointers that backs up to the last * whenever the characters disagree.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

/** Row i, column j of the table is 1 if the first i characters of the pattern match the first j of the text. */
function matchTable(text: TracedText, pattern: TracedText, t: Tracer): boolean {
  const n = text.size();
  const m = pattern.size();
  const table = t.table('matches', ['', ...pattern.toString()], ['', ...text.toString()]);
  table.set(0, 0, 1); // the empty pattern matches the empty text
  for (let j = 1; j <= n; j++) {
    table.set(0, j, 0); // and nothing longer
  }
  for (let i = 1; i <= m; i++) {
    const p = pattern.get(i - 1);
    for (let j = 0; j <= n; j++) {
      let value: number;
      if (p === '*') {
        // The * matches nothing (the row above), or one more character than it did to the left.
        const above = table.get(i - 1, j);
        if (above === 1) {
          value = 1;
        } else if (j > 0) {
          value = table.get(i, j - 1);
        } else {
          value = 0;
        }
      } else if (j === 0) {
        value = 0; // a ? or a letter needs a character
      } else if (p === '?' || text.equal(j - 1, pattern, i - 1)) {
        value = table.get(i - 1, j - 1); // this character matches: the rest must match without it
      } else {
        value = 0;
      }
      table.set(i, j, value);
    }
  }
  const matched = table.value(m, n) === 1;
  if (matched) {
    traceBack(table, pattern, text);
  } else {
    table.mark(m, n, 'rejected');
  }
  return matched;
}

/** Follow one way the pattern matches back from the corner, marking the cells it passes through. */
function traceBack(table: TracedGrid, pattern: TracedText, text: TracedText): void {
  let i = pattern.size();
  let j = text.size();
  table.mark(i, j, 'path');
  while (i > 0 || j > 0) {
    if (i > 0 && pattern.peek(i - 1) === '*') {
      if (j > 0 && table.value(i, j - 1) === 1) {
        text.mark(j - 1, 'visited'); // swallowed by the *
        j -= 1;
      } else {
        i -= 1;
      }
    } else {
      text.mark(j - 1, 'done'); // matched by a letter or a ?
      i -= 1;
      j -= 1;
    }
    table.mark(i, j, 'path');
  }
}

/** Match characters left to right. On a mismatch, let the last * swallow one more character and retry after it. */
function matchGreedy(text: TracedText, pattern: TracedText, t: Tracer): boolean {
  const n = text.size();
  const m = pattern.size();
  let i = 0; // the next character of the text
  let j = 0; // the next character of the pattern
  let star = -1; // where the last * seen in the pattern is, or -1
  let starFrom = 0; // where in the text that * begins
  let resume = 0; // where in the text the pattern after the * starts: the * swallowed the characters between
  while (i < n) {
    text.pointer('i', i);
    pattern.pointer('j', j);
    const p = j < m ? pattern.get(j) : '';
    if (p === '*') {
      if (resume > starFrom) {
        text.range('star span', 0, -1); // the earlier * is settled
      }
      star = j; // try the * on nothing first
      starFrom = i;
      resume = i;
      pattern.pointer('star', star);
      j += 1;
    } else if (p !== '' && (p === '?' || text.equal(i, pattern, j))) {
      i += 1;
      j += 1;
    } else if (star >= 0) {
      // Back up: the last * swallows one more character, and the pattern after it starts again there.
      resume += 1;
      text.range('star span', starFrom, resume - 1);
      i = resume;
      j = star + 1;
    } else {
      t.note(`Text position ${i} cannot be matched and there is no * to fall back on`);
      break;
    }
  }
  if (i === n) {
    while (j < m && pattern.get(j) === '*') {
      j += 1; // a * left at the end matches nothing
    }
  }
  text.pointer('i', -1);
  pattern.pointer('j', j < m ? j : -1);
  return i === n && j === m;
}

interface Input {
  text: string;
  pattern: string;
  method: string;
}

export function run(input: Input, t: Tracer): void {
  const text = t.text('text', input.text);
  const pattern = t.text('pattern', input.pattern);
  let matched: boolean;
  if (input.method === 'table') {
    t.legend('visited', 'Swallowed by *');
    t.legend('done', 'Matched');
    matched = matchTable(text, pattern, t);
  } else {
    matched = matchGreedy(text, pattern, t);
  }
  t.set('match', matched ? 'yes' : 'no');
}
