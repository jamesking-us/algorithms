// Suffix array: the suffixes of a text in sorted order, built by prefix doubling, with Kasai's LCP array and a search.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

const RANK = 0; // the rows of the table of keys: one column for each position of the text
const NEXT = 1;
const SA = 0; // the rows of the table of sorted suffixes: one column for each place in the order
const LCP = 1;

/**
 * Sort the suffixes of a non-empty text by prefix doubling.
 *
 * Returns two tables. Row `sa` of the second lists the starting positions of the suffixes
 * in sorted order; row `rank` of the first ends as its inverse, the place of every suffix
 * in that order.
 */
function suffixArray(text: TracedText, t: Tracer): [TracedGrid, TracedGrid] {
  const n = text.size();
  const s = text.toString();
  const keys = t.table('keys', ['rank', 'next'], [...s]);
  const order = t.table('sorted', ['sa', 'lcp'], Array.from({ length: n }, (_, j) => String(j)));

  // To begin with, a suffix is ranked by its first character alone.
  t.note('Rank every suffix by its first character');
  const letters = [...new Set(s)].sort((a, b) => (a < b ? -1 : a > b ? 1 : 0));
  for (let i = 0; i < n; i++) {
    keys.set(RANK, i, letters.indexOf(s[i]));
  }

  const pair = (i: number): [number, number] => [keys.value(RANK, i), keys.value(NEXT, i)];
  const samePair = (a: [number, number], b: [number, number]): boolean => a[0] === b[0] && a[1] === b[1];

  const settled: boolean[] = new Array<boolean>(n).fill(false); // by place in the order: is the suffix there in its final place?
  let k = 1; // the ranks say how the suffixes compare on their first k characters
  while (true) {
    // The first 2k characters of a suffix are its first k, then the first k of the suffix
    // k places on. A suffix that ends before that gets -1, which sorts before every rank.
    t.note(`Sort by the first ${2 * k} characters: pair each rank with the rank ${k} to its right`);
    for (let i = 0; i < n; i++) {
      keys.set(NEXT, i, i + k < n ? keys.value(RANK, i + k) : -1);
    }
    const byPair = Array.from({ length: n }, (_, i) => i).sort((a, b) => {
      const pa = pair(a);
      const pb = pair(b);
      return pa[0] - pb[0] || pa[1] - pb[1] || a - b;
    });
    for (let j = 0; j < n; j++) {
      order.set(SA, j, byPair[j]);
    }

    // Number the pairs in sorted order. Equal pairs are equal first 2k characters: one rank.
    const ranks: number[] = new Array<number>(n).fill(0); // by place in the order
    for (let j = 1; j < n; j++) {
      ranks[j] = samePair(pair(byPair[j]), pair(byPair[j - 1])) ? ranks[j - 1] : ranks[j - 1] + 1;
    }
    for (let j = 0; j < n; j++) {
      keys.set(RANK, byPair[j], ranks[j]);
      const alone = (j === 0 || ranks[j - 1] !== ranks[j]) && (j === n - 1 || ranks[j + 1] !== ranks[j]);
      if (alone && !settled[j]) {
        order.mark(SA, j, 'done'); // no other suffix shares its rank: it will not move again
        settled[j] = true;
      }
    }
    if (ranks[n - 1] === n - 1) { // every suffix has a rank of its own: the order is final
      break;
    }
    k *= 2;
  }
  return [keys, order];
}

/**
 * Kasai's algorithm: fill row `lcp`.
 *
 * Entry j is the number of leading characters that the suffix in place j shares with the
 * suffix in place j - 1, its neighbour in sorted order.
 */
function lcpArray(text: TracedText, keys: TracedGrid, order: TracedGrid): void {
  const n = text.size();
  order.set(LCP, 0, 0); // the first suffix has none before it
  let shared = 0;
  for (let i = 0; i < n; i++) { // the suffixes in the order of the text: each is the one before with a character removed
    const j = keys.get(RANK, i);
    if (j === 0) {
      shared = 0;
      continue;
    }
    const neighbour = order.get(SA, j - 1);
    text.range('suffix', i, n - 1);
    text.range('neighbour', neighbour, n - 1);
    while (i + shared < n && neighbour + shared < n && text.equal(i + shared, text, neighbour + shared)) {
      shared += 1;
    }
    order.set(LCP, j, shared);
    if (shared > 0) {
      shared -= 1; // the next suffix keeps all but the first of these characters
    }
  }
  text.range('suffix', 0, -1);
  text.range('neighbour', 0, -1);
}

/** The longest substring that occurs at least twice: the largest entry of row `lcp`. */
function longestRepeat(text: TracedText, order: TracedGrid, t: Tracer): string {
  let best = 0;
  for (let j = 1; j < text.size(); j++) {
    if (order.value(LCP, j) > order.value(LCP, best)) {
      best = j;
    }
  }
  const length = order.value(LCP, best);
  if (length === 0) {
    t.note('Every entry of lcp is 0: no character occurs twice');
    return '';
  }
  const start = order.value(SA, best);
  order.mark(LCP, best, 'path');
  text.range('repeat', start, start + length - 1);
  const repeat = text.toString().slice(start, start + length);
  t.note(`The largest entry of lcp is ${length}: "${repeat}" is the longest substring that occurs twice`);
  return repeat;
}

/**
 * Compare the suffix that starts at `start` with the pattern.
 *
 * Returns -1 if the suffix sorts before the pattern, 0 if it begins with the pattern,
 * and 1 if it sorts after it.
 */
function compare(text: TracedText, start: number, pattern: TracedText): number {
  pattern.align(text, start);
  for (let c = 0; c < pattern.size(); c++) {
    if (start + c === text.size()) {
      return -1; // the suffix ran out first: a string sorts before any longer string it begins
    }
    if (!text.equal(start + c, pattern, c)) {
      return text.peek(start + c) < pattern.peek(c) ? -1 : 1;
    }
  }
  return 0;
}

/** Every position at which the non-empty pattern occurs in the text, in increasing order. */
function findAll(text: TracedText, pattern: TracedText, order: TracedGrid, t: Tracer): number[] {
  const n = text.size();
  const m = pattern.size();
  // Binary search for the first suffix that does not sort before the pattern: its place is in lo..hi.
  let lo = 0;
  let hi = n;
  let begins = false; // does the suffix in place hi begin with the pattern?
  t.set('lo', lo);
  t.set('hi', hi);
  while (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    const start = order.get(SA, mid);
    const verdict = compare(text, start, pattern);
    if (verdict < 0) {
      lo = mid + 1;
      t.set('lo', lo);
    } else {
      hi = mid;
      begins = verdict === 0;
      t.set('hi', hi);
    }
  }

  // The suffixes that begin with the pattern stand together in the order, and lcp says where they stop.
  const found: number[] = [];
  if (begins) {
    let j = lo;
    found.push(order.value(SA, j));
    order.mark(SA, j, 'path');
    j += 1;
    while (j < n && order.get(LCP, j) >= m) {
      found.push(order.value(SA, j));
      order.mark(SA, j, 'path');
      j += 1;
    }
  }
  found.sort((a, b) => a - b);
  return found;
}

interface Input {
  text: string;
  pattern?: string;
}

export function run(input: Input, t: Tracer): void {
  const text = t.text('text', input.text);
  const pattern = input.pattern !== undefined ? t.text('pattern', input.pattern) : null;
  const [keys, order] = suffixArray(text, t);
  lcpArray(text, keys, order);
  if (pattern !== null) {
    const found = findAll(text, pattern, order, t);
    if (found.length > 0) {
      t.set('matches', found.map((position) => String(position)).join(', '));
    } else {
      t.note('The pattern does not occur in the text');
    }
  } else {
    longestRepeat(text, order, t);
  }
}
