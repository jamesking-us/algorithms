// Chunking text for retrieval: cut a document into pieces small enough to index and retrieve one at
// a time, either every fixed number of tokens with an overlap, or at paragraph and sentence ends up to a
// size limit. A token here is a whitespace-separated word.
import type { TracedGrid, Tracer } from '#algoviz';

const ENDS = 0; // the two rows above the chunks
const FACT = 1;

type Chunk = [number, number];

/** The whitespace-separated words of a text. */
function splitWords(text: string): string[] {
  const found: string[] = [];
  let word = '';
  for (const ch of text) {
    if (ch !== ' ') {
      word += ch;
    } else if (word !== '') {
      found.push(word);
      word = '';
    }
  }
  if (word !== '') {
    found.push(word);
  }
  return found;
}

/** Chunks of `size` tokens, each starting `size - overlap` tokens after the one before.
 *
 * A chunk is returned as its first and last token. The last chunk may be shorter. */
function fixedChunks(table: TracedGrid, count: number, size: number, overlap: number): Chunk[] {
  const chunks: Chunk[] = [];
  const step = size - overlap;
  let start = 0;
  while (start < count) {
    const end = Math.min(start + size, count) - 1;
    const row = table.addRow(`fixed ${chunks.length + 1}`);
    for (let k = start; k <= end; k++) {
      table.set(row, k, k - start + 1); // the chunk takes one more token
    }
    chunks.push([start, end]);
    if (end === count - 1) {
      break;
    }
    start += step;
  }
  return chunks;
}

/** The best token to end a chunk on, among tokens start..reach.
 *
 * That is the last one that ends a paragraph; failing that, the last one that ends a sentence;
 * failing that, `reach` itself, which cuts a sentence in two. */
function lastBreak(sentenceEnd: boolean[], paragraphEnd: boolean[], start: number, reach: number): number {
  if (reach === sentenceEnd.length - 1) {
    return reach; // the rest of the document fits
  }
  for (let k = reach; k > start - 1; k--) {
    if (paragraphEnd[k]) {
      return k;
    }
  }
  for (let k = reach; k > start - 1; k--) {
    if (sentenceEnd[k]) {
      return k;
    }
  }
  return reach;
}

/** Chunks of at most `limit` tokens that end at a paragraph or sentence end wherever one is in reach. */
function boundaryChunks(table: TracedGrid, sentenceEnd: boolean[], paragraphEnd: boolean[], limit: number): Chunk[] {
  const chunks: Chunk[] = [];
  const count = sentenceEnd.length;
  let start = 0;
  while (start < count) {
    const reach = Math.min(start + limit, count) - 1;
    const row = table.addRow(`boundary ${chunks.length + 1}`);
    for (let k = start; k <= reach; k++) {
      table.set(row, k, k - start + 1); // take as many tokens as the limit allows
    }
    const end = lastBreak(sentenceEnd, paragraphEnd, start, reach);
    for (let k = reach; k > end; k--) {
      table.clear(row, k); // then give back the tokens after the break
    }
    chunks.push([start, end]);
    start = end + 1;
  }
  return chunks;
}

/** The first and last token of the first place the phrase's words occur in a row, or (-1, -1). */
function findPhrase(words: string[], phrase: string[]): Chunk {
  for (let first = 0; first < words.length - phrase.length + 1; first++) {
    let matched = 0;
    while (matched < phrase.length && words[first + matched] === phrase[matched]) {
      matched++;
    }
    if (matched === phrase.length && matched > 0) {
      return [first, first + matched - 1];
    }
  }
  return [-1, -1];
}

/** The first chunk that contains tokens first..last entirely, or -1 if every chunk misses some. */
function holder(chunks: Chunk[], first: number, last: number): number {
  for (let c = 0; c < chunks.length; c++) {
    if (chunks[c][0] <= first && last <= chunks[c][1]) {
      return c;
    }
  }
  return -1;
}

/** Say which chunks hold the fact, whole or in part. The chunks' rows start at row `top`. */
function report(t: Tracer, table: TracedGrid, method: string, top: number, chunks: Chunk[], fact: Chunk): void {
  if (fact[0] < 0) {
    return;
  }
  const held = table.cols() - 1;
  for (let c = 0; c < chunks.length; c++) {
    const [first, last] = chunks[c];
    if (first <= fact[0] && fact[1] <= last) {
      table.setText(top + c, held, 'all');
      table.mark(top + c, held, 'done');
    } else if (first <= fact[1] && fact[0] <= last) {
      table.setText(top + c, held, 'part');
      table.mark(top + c, held, 'rejected');
    }
  }
  const whole = holder(chunks, fact[0], fact[1]);
  if (whole >= 0) {
    t.note(`The chunk ${method} ${whole + 1} holds the whole fact`);
  } else {
    t.note(`The fact is cut: no ${method} chunk holds all of it`);
  }
}

interface Input {
  paragraphs: string[];
  fact: string;
  size: number;
  overlap: number;
  limit: number;
}

export function run(input: Input, t: Tracer): void {
  const words: string[] = [];
  const paragraphEnd: boolean[] = [];
  for (const paragraph of input.paragraphs) {
    for (const word of splitWords(paragraph)) {
      words.push(word);
      paragraphEnd.push(false);
    }
    if (words.length > 0) {
      paragraphEnd[paragraphEnd.length - 1] = true;
    }
  }
  const sentenceEnd = words.map((word) => '.!?'.includes(word[word.length - 1]));
  const fact = findPhrase(words, splitWords(input.fact));

  const table = t.table('chunks', ['ends', 'fact'], [...words, 'fact held']);
  t.legend('target', 'The fact');
  t.legend('done', 'Holds the whole fact');
  t.legend('rejected', 'Holds part of the fact');
  t.set('tokens', words.length);
  for (let k = 0; k < words.length; k++) {
    if (paragraphEnd[k]) {
      table.setText(ENDS, k, 'P');
    } else if (sentenceEnd[k]) {
      table.setText(ENDS, k, 'S');
    }
  }
  if (fact[0] >= 0) {
    for (let k = fact[0]; k <= fact[1]; k++) {
      table.mark(FACT, k, 'target');
    }
  }

  t.set('size', input.size);
  t.set('overlap', input.overlap);
  let chunks = fixedChunks(table, words.length, input.size, input.overlap);
  report(t, table, 'fixed', 2, chunks, fact);

  t.set('limit', input.limit);
  const top = table.rows();
  chunks = boundaryChunks(table, sentenceEnd, paragraphEnd, input.limit);
  report(t, table, 'boundary', top, chunks, fact);
}
