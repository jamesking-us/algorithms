// Byte-pair encoding: build a vocabulary by merging the most frequent pair of neighbouring symbols, over and over,
// then split new text with the same merges.
import type { TracedGrid, TracedList, Tracer } from '#algoviz';

const LEFT = 0; // the rows of the pair table: one column for each pair
const RIGHT = 1;
const COUNT = 2;
const TOKEN = 0; // the rows of the vocabulary: one column for each token id
const FROM_LEFT = 1;
const FROM_RIGHT = 2;
const UNKNOWN = -1; // the id of a symbol the vocabulary does not have

type Pair = [string, string];

/** A table of short texts that rewrites only the cells whose content changes. */
class Sheet {
  table: TracedGrid;
  shown: string[][];

  constructor(table: TracedGrid) {
    this.table = table;
    this.shown = Array.from({ length: table.rows() }, () => new Array<string>(table.cols()).fill(''));
  }

  write(r: number, c: number, text: string): void {
    if (this.shown[r][c] === text) {
      return;
    }
    this.shown[r][c] = text;
    if (text === '') {
      this.table.clear(r, c);
    } else {
      this.table.setText(r, c, text);
    }
  }

  /** Show `symbols` from the left of row `r` and empty the cells after them. */
  writeRow(r: number, symbols: string[]): void {
    for (let c = 0; c < this.table.cols(); c++) {
      this.write(r, c, c < symbols.length ? symbols[c] : '');
    }
  }
}

/** The words of a text: the stretches between spaces. */
function splitWords(text: string): string[] {
  return text.split(' ').filter((word) => word !== '');
}

/** The place of a pair in the list, or -1. */
function indexOfPair(pairs: Pair[], pair: Pair): number {
  return pairs.findIndex((p) => p[0] === pair[0] && p[1] === pair[1]);
}

/** Every pair of neighbouring symbols and how often it occurs in the corpus, in the order the pairs are first met.
 *
 * A word that occurs `counts[w]` times adds that much for each place the pair occurs in it. */
function countPairs(words: string[][], counts: number[]): [Pair[], number[]] {
  const pairs: Pair[] = [];
  const totals: number[] = [];
  for (let w = 0; w < words.length; w++) {
    const symbols = words[w];
    for (let i = 0; i < symbols.length - 1; i++) {
      const pair: Pair = [symbols[i], symbols[i + 1]];
      if (indexOfPair(pairs, pair) < 0) {
        pairs.push(pair);
        totals.push(0);
      }
      totals[indexOfPair(pairs, pair)] += counts[w];
    }
  }
  return [pairs, totals];
}

/** Replace each `left` followed by `right` with the one symbol `left + right`, scanning from the left. */
function merge(symbols: string[], left: string, right: string): string[] {
  const merged: string[] = [];
  let i = 0;
  while (i < symbols.length) {
    if (i + 1 < symbols.length && symbols[i] === left && symbols[i + 1] === right) {
      merged.push(left + right);
      i += 2;
    } else {
      merged.push(symbols[i]);
      i += 1;
    }
  }
  return merged;
}

/** Merge the most frequent pair, at most `limit` times. Returns the merges in the order they were made.
 *
 * `words` holds each distinct word as its list of symbols and is rewritten in place; every merge
 * adds its new symbol to `tokens`, so a token's id is its place in that list. */
function train(
  words: string[][],
  counts: number[],
  limit: number,
  tokens: string[],
  wordSheet: Sheet,
  pairSheet: Sheet,
  vocabulary: TracedGrid,
  t: Tracer,
): Pair[] {
  const merges: Pair[] = [];
  while (merges.length < limit) {
    const [pairs, totals] = countPairs(words, counts);
    for (let k = 0; k < pairSheet.table.cols(); k++) {
      pairSheet.write(LEFT, k, k < pairs.length ? pairs[k][0] : '');
      pairSheet.write(RIGHT, k, k < pairs.length ? pairs[k][1] : '');
      pairSheet.write(COUNT, k, k < pairs.length ? String(totals[k]) : '');
    }
    if (pairs.length === 0) {
      t.note('Every word is one token: there is no pair left to merge');
      break;
    }
    let best = 0; // the most frequent pair; of several equally frequent, the one met first
    for (let k = 1; k < pairs.length; k++) {
      if (totals[k] > totals[best]) {
        best = k;
      }
    }
    const [left, right] = pairs[best];
    pairSheet.table.mark(COUNT, best, 'pivot');
    merges.push([left, right]);
    t.set('merges', merges.length);
    const token = tokens.length;
    tokens.push(left + right);
    vocabulary.setText(TOKEN, token, left + right);
    vocabulary.setText(FROM_LEFT, token, left);
    vocabulary.setText(FROM_RIGHT, token, right);
    for (let w = 0; w < words.length; w++) {
      words[w] = merge(words[w], left, right);
      wordSheet.writeRow(w, words[w]);
    }
    pairSheet.table.mark(COUNT, best, 'idle');
  }
  return merges;
}

/** Split each word into characters, then apply the merges in the order they were learned. Returns the token ids.
 *
 * `base` is the number of single characters in the vocabulary, so merge m made token `base + m`. */
function encode(
  text: string[],
  merges: Pair[],
  tokens: string[],
  base: number,
  sheet: Sheet,
  vocabulary: TracedGrid,
  ids: TracedList<number>,
  t: Tracer,
): number[] {
  const words = text.map((word) => [...word]);
  for (let w = 0; w < words.length; w++) {
    sheet.writeRow(w, words[w]);
  }
  for (let m = 0; m < merges.length; m++) {
    const [left, right] = merges[m];
    vocabulary.mark(TOKEN, base + m, 'active');
    let used = false;
    for (let w = 0; w < words.length; w++) {
      const merged = merge(words[w], left, right);
      if (merged.length < words[w].length) {
        used = true;
        words[w] = merged;
        sheet.writeRow(w, merged);
      }
    }
    vocabulary.mark(TOKEN, base + m, used ? 'visited' : 'idle');
  }
  const encoded: number[] = [];
  for (let w = 0; w < words.length; w++) {
    for (let c = 0; c < words[w].length; c++) {
      const token = tokens.includes(words[w][c]) ? tokens.indexOf(words[w][c]) : UNKNOWN;
      if (token === UNKNOWN) {
        sheet.table.mark(w, c, 'rejected'); // a character the training text never had
      }
      ids.append(token);
      encoded.push(token);
    }
    t.note(`${text[w]} = ${words[w].join(' + ')}`);
  }
  return encoded;
}

interface Input {
  corpus: string;
  merges: number;
  encode: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Most frequent pair');
  t.legend('active', 'Merge being applied');
  t.legend('visited', 'Merge used');
  t.legend('rejected', 'Not in the vocabulary');
  // The corpus as its distinct words, each with the number of times it occurs.
  const distinct: string[] = [];
  const counts: number[] = [];
  for (const word of splitWords(input.corpus)) {
    if (!distinct.includes(word)) {
      distinct.push(word);
      counts.push(0);
    }
    counts[distinct.indexOf(word)] += 1;
  }
  const words = distinct.map((word) => [...word]);
  const limit = input.merges;

  // The vocabulary starts as the single characters, in the order they first appear.
  const tokens: string[] = [];
  for (const symbols of words) {
    for (const ch of symbols) {
      if (!tokens.includes(ch)) {
        tokens.push(ch);
      }
    }
  }
  const base = tokens.length;

  const longest = Math.max(...distinct.map((word) => word.length));
  let places = 0; // the number of neighbouring pairs in the corpus: no round can have more different pairs
  for (const word of distinct) {
    places += word.length - 1;
  }
  const wordTable = t.table(
    'words',
    distinct.map((word, w) => `${word} x${counts[w]}`),
    Array.from({ length: longest }, (_, c) => String(c + 1)),
  );
  const pairTable = t.table('pair counts', ['left', 'right', 'count'], Array.from({ length: Math.max(1, places) }, (_, k) => String(k + 1)));
  const vocabulary = t.table('vocabulary', ['token', 'left', 'right'], Array.from({ length: base + limit }, (_, k) => String(k)));
  const wordSheet = new Sheet(wordTable);
  for (let w = 0; w < words.length; w++) {
    wordSheet.writeRow(w, words[w]);
  }
  for (let k = 0; k < base; k++) {
    vocabulary.setText(TOKEN, k, tokens[k]);
  }
  const merges = train(words, counts, limit, tokens, wordSheet, new Sheet(pairTable), vocabulary, t);
  t.note(`Training is over: ${base} characters and ${merges.length} merges make ${tokens.length} tokens`);

  const text = splitWords(input.encode);
  if (text.length === 0) {
    return;
  }
  const encoding = t.table(
    'encoding',
    text,
    Array.from({ length: Math.max(...text.map((word) => word.length)) }, (_, c) => String(c + 1)),
  );
  const ids = t.list('token ids');
  encode(text, merges, tokens, base, new Sheet(encoding), vocabulary, ids, t);
}
