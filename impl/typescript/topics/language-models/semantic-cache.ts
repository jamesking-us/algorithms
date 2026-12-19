// Semantic cache: keep the answers to earlier questions, and answer a new question from the cache when
// it is close enough in meaning to a stored one. Closeness is the cosine similarity of the two questions'
// embedding vectors, compared with a threshold; an entry can also expire after a time to live. Here an
// embedding is a plain count of the question's words, and the model is a lookup table: each scripted
// request carries the answer a call would return at that moment. The cache logic is the real mechanism.
import type { TracedGrid, Tracer } from '#algoviz';

const NEVER = -1; // an entry with no time to live does not expire

/** The words of a text, separated by spaces. */
function splitWords(text: string): string[] {
  const words: string[] = [];
  let word = '';
  for (const ch of text) {
    if (ch === ' ') {
      if (word !== '') {
        words.push(word);
      }
      word = '';
    } else {
      word += ch;
    }
  }
  if (word !== '') {
    words.push(word);
  }
  return words;
}

/** A bag-of-words embedding: one dimension per word ever seen, holding how often the word occurs in
 * the question. A stand-in for a model's embedding, which would also place different words with the
 * same meaning close together. */
function embed(question: string, vocabulary: string[]): number[] {
  const vector = new Array<number>(vocabulary.length).fill(0);
  for (const word of splitWords(question)) {
    if (!vocabulary.includes(word)) {
      vocabulary.push(word);
      vector.push(0);
    }
    vector[vocabulary.indexOf(word)] += 1;
  }
  return vector;
}

/** The dot product. A vector made when fewer words were known is shorter: its missing entries are 0. */
function dot(a: number[], b: number[]): number {
  let total = 0;
  for (let k = 0; k < Math.min(a.length, b.length); k++) {
    total += a[k] * b[k];
  }
  return total;
}

/** The cosine of the angle between two count vectors as a whole percentage, rounded down: the
 * largest p with (p / 100)^2 * |a|^2 * |b|^2 <= (a . b)^2. Whole numbers only, so no rounding
 * differences. */
function similarity(a: number[], b: number[]): number {
  const product = dot(a, b);
  const lengths = dot(a, a) * dot(b, b);
  if (lengths === 0) {
    return 0;
  }
  let percent = 0;
  while (percent < 100 && (percent + 1) * (percent + 1) * lengths <= 10000 * product * product) {
    percent += 1;
  }
  return percent;
}

/** Is the question at a smaller angle to vector a than to vector b? Compares the two squared cosines
 * by cross-multiplying, so that nothing is rounded. The question's own length is on both sides. Both
 * vectors share a word with the question, so neither is empty. */
function closer(question: number[], a: number[], b: number[]): boolean {
  const dotA = dot(question, a);
  const dotB = dot(question, b);
  return dotA * dotA * dot(b, b) > dotB * dotB * dot(a, a);
}

/** Stored questions with their vectors and answers. Entry k was stored by request k + 1 and has
 * column k of the table. */
class SemanticCache {
  readonly threshold: number;
  readonly ttl: number;
  readonly table: TracedGrid;
  readonly columns: number[] = []; // the table column of each entry
  readonly vectors: number[][] = [];
  readonly answers: string[] = [];
  readonly expires: number[] = [];

  constructor(threshold: number, ttl: number, table: TracedGrid) {
    this.threshold = threshold;
    this.ttl = ttl;
    this.table = table;
  }

  /** Compare the question with every live entry. Return the entry that is most similar, if its
   * similarity reaches the threshold, else -1. Of two equally similar the older wins. */
  lookup(row: number, vector: number[], now: number): number {
    let best = -1;
    for (let k = 0; k < this.vectors.length; k++) {
      if (this.expires[k] !== NEVER && this.expires[k] <= now) {
        this.table.setText(row, this.columns[k], 'old');
        this.table.mark(row, this.columns[k], 'frontier');
        continue;
      }
      this.table.set(row, this.columns[k], similarity(vector, this.vectors[k]));
      if (dot(vector, this.vectors[k]) === 0) {
        continue; // no word in common: never a match, whatever the threshold
      }
      if (best < 0 || closer(vector, this.vectors[k], this.vectors[best])) {
        best = k;
      }
    }
    if (best >= 0 && similarity(vector, this.vectors[best]) >= this.threshold) {
      return best;
    }
    return -1;
  }

  store(column: number, vector: number[], answer: string, now: number): void {
    this.columns.push(column);
    this.vectors.push(vector);
    this.answers.push(answer);
    this.expires.push(this.ttl > 0 ? now + this.ttl : NEVER);
  }
}

interface Request {
  at: number;
  question: string;
  answer: string;
}

/** Answer every request, from the cache where it allows. Return how many calls reached the model,
 * how many were saved, and how many of the saved ones served a wrong answer. */
function serve(requests: Request[], threshold: number, ttl: number, table: TracedGrid, t: Tracer): [number, number, number] {
  const cache = new SemanticCache(threshold, ttl, table);
  const vocabulary: string[] = [];
  const served = requests.length; // the column that says where each answer came from
  let calls = 0;
  let saved = 0;
  let wrong = 0;
  for (let i = 0; i < requests.length; i++) {
    const question = requests[i].question;
    const fresh = requests[i].answer; // what the model stand-in says if it is called now
    const now = requests[i].at;
    t.set('minute', now);
    const vector = embed(question, vocabulary);
    const hit = cache.lookup(i, vector, now);
    if (hit < 0) {
      calls += 1;
      cache.store(i, vector, fresh, now);
      table.setText(i, served, 'call');
      table.mark(i, served, 'active');
      t.set('model calls', calls);
      continue;
    }
    saved += 1;
    const column = cache.columns[hit];
    table.setText(i, served, `#${column + 1}`);
    t.set('calls saved', saved);
    if (cache.answers[hit] === fresh) {
      table.mark(i, column, 'done');
      table.mark(i, served, 'done');
      if (saved === 1) {
        t.note(
          `"${question}" is ${similarity(vector, cache.vectors[hit])}% similar to stored question ` +
            `${column + 1}, at or above the threshold of ${threshold}%: its answer is served and the ` +
            `model is not called`,
        );
      }
    } else {
      wrong += 1;
      table.mark(i, column, 'target');
      table.mark(i, served, 'target');
      t.set('wrong answers served', wrong);
      t.note(
        `"${question}" is served the answer stored for question ${column + 1}, "${cache.answers[hit]}". ` +
          `A call would have said "${fresh}"`,
      );
    }
  }
  return [calls, saved, wrong];
}

interface Input {
  requests: Request[];
  threshold: number;
  ttl: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Model called, answer stored');
  t.legend('done', 'Served from the cache');
  t.legend('target', 'Wrong answer served from the cache');
  t.legend('frontier', 'Expired entry');
  const requests = input.requests;
  const threshold = input.threshold;
  const ttl = input.ttl;
  const count = requests.length;
  const table = t.table(
    'similarity',
    requests.map((r, i) => `${i + 1} ${r.question}`),
    [...requests.map((_, i) => String(i + 1)), 'answer from'],
  );
  t.note(
    'Row i is request i. Column j holds its similarity, in percent, to the question stored by request j, ' +
      'if that request reached the model and its answer was stored',
  );
  t.set('threshold (%)', threshold);
  if (ttl > 0) {
    t.set('time to live (minutes)', ttl);
  }
  t.set('model calls', 0);
  t.set('calls saved', 0);
  t.set('wrong answers served', 0);
  const [calls, saved, wrong] = serve(requests, threshold, ttl, table, t);
  if (saved === 0) {
    t.note(`Nothing reaches ${threshold}%: all ${calls} requests go to the model and the cache saves nothing`);
  } else {
    t.note(`${calls} of ${count} requests reached the model and ${saved} were answered from the cache, ${wrong} of them wrongly`);
  }
}
