// BM25: rank documents for a keyword query. A query word counts for more the rarer it is in the
// collection and the more often it occurs in the document, with less gain from each repeat, and
// occurrences in a long document count for less. A token here is a whitespace-separated word.
import { fmath, type TracedGrid, type Tracer } from '#algoviz';

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.floor(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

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

/** The different words of a list, in order of first appearance. */
function distinct(words: string[]): string[] {
  const found: string[] = [];
  for (const word of words) {
    if (!found.includes(word)) {
      found.push(word);
    }
  }
  return found;
}

/** How much one occurrence of a word is worth: large for a word few documents contain, near zero for one in all. */
function inverseDocumentFrequency(documents: number, containing: number): number {
  return fmath.log(1.0 + (documents - containing + 0.5) / (containing + 0.5));
}

/** One query word's part of one document's score. */
function termScore(idf: number, frequency: number, length: number, averageLength: number, k1: number, b: number): number {
  if (frequency === 0) {
    return 0.0;
  }
  const crowding = 1.0 - b + (b * length) / averageLength; // 1 for a document of average length
  return (idf * frequency * (k1 + 1.0)) / (frequency + k1 * crowding);
}

/** A small collection ready to be searched: for each document its length and how often each
 * query word occurs in it, in the table `counts`, and the scores as they are worked out. */
class Bm25 {
  t: Tracer;
  documents: string[];
  words: string[];
  k1: number;
  b: number;
  counts: TracedGrid;
  scores: TracedGrid;
  averageLength = 1.0;
  idf: number[] = [];

  constructor(t: Tracer, documents: string[], words: string[], k1: number, b: number) {
    this.t = t;
    this.documents = documents;
    this.words = words;
    this.k1 = k1;
    this.b = b;
    const rows = documents.map((document, d) => `D${d + 1}: ${document}`);
    this.counts = t.table('counts', [...rows, 'documents with the word', 'idf'], [...words, 'length']);
    this.scores = t.table('scores', documents.map((_, d) => `D${d + 1}`), [...words, 'score', 'rank']);
  }

  /** Count the document's tokens and how often each query word occurs among them. */
  countDocument(d: number): void {
    const tokens = splitWords(this.documents[d]);
    for (let j = 0; j < this.words.length; j++) {
      let frequency = 0;
      for (const token of tokens) {
        if (token === this.words[j]) {
          frequency++;
        }
      }
      this.counts.set(d, j, frequency);
    }
    this.counts.set(d, this.words.length, tokens.length);
  }

  /** Work out the average document length and each query word's inverse document frequency. */
  weighWords(): void {
    const documents = this.documents.length;
    let total = 0;
    for (let d = 0; d < documents; d++) {
      total += this.counts.value(d, this.words.length);
    }
    if (total > 0) {
      this.averageLength = total / documents;
    }
    this.t.set('average length', decimal(this.averageLength));
    for (let j = 0; j < this.words.length; j++) {
      let containing = 0;
      for (let d = 0; d < documents; d++) {
        if (this.counts.get(d, j) > 0) {
          containing++;
        }
      }
      this.counts.set(documents, j, containing);
      this.idf.push(inverseDocumentFrequency(documents, containing));
      this.counts.setReal(documents + 1, j, this.idf[j]);
    }
  }

  /** The document's BM25 score: the sum of every query word's part. */
  score(d: number): number {
    const length = this.counts.get(d, this.words.length);
    let total = 0.0;
    for (let j = 0; j < this.words.length; j++) {
      const frequency = this.counts.get(d, j);
      const part = termScore(this.idf[j], frequency, length, this.averageLength, this.k1, this.b);
      this.scores.setReal(d, j, part);
      total += part;
    }
    this.scores.setReal(d, this.words.length, total);
    return total;
  }
}

/** The documents from highest score to lowest. Equal scores keep their original order. */
function ranking(scores: number[]): number[] {
  const order: number[] = [];
  for (let d = 0; d < scores.length; d++) {
    let place = order.length;
    while (place > 0 && scores[d] > scores[order[place - 1]]) {
      place--;
    }
    order.splice(place, 0, d);
  }
  return order;
}

interface Input {
  documents: string[];
  query: string;
  k1: number;
  b: number;
}

export function run(input: Input, t: Tracer): void {
  const documents = input.documents;
  const words = distinct(splitWords(input.query));
  t.legend('path', 'Best match');
  t.set('query', input.query);
  t.set('k1', decimal(input.k1));
  t.set('b', decimal(input.b));
  const index = new Bm25(t, documents, words, input.k1, input.b);
  for (let d = 0; d < documents.length; d++) {
    index.countDocument(d);
  }
  index.weighWords();
  const scores = documents.map((_, d) => index.score(d));
  const order = ranking(scores);
  for (let rank = 0; rank < order.length; rank++) {
    index.scores.set(order[rank], words.length + 1, rank + 1);
  }
  if (order.length > 0) {
    index.scores.mark(order[0], words.length, 'path');
    index.scores.mark(order[0], words.length + 1, 'path');
    t.set('best', `D${order[0] + 1}`);
  }
}
