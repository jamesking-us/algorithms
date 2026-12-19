// Retrieval-augmented generation: split a small corpus into chunks, find the chunks that best match
// a question, put them in the prompt within a token budget, and answer from the prompt. The "model" is
// a scripted stand-in that can only copy a sentence it was given. A token is a whitespace-separated word.
import type { TracedGrid, Tracer } from '#algoviz';

const OVERLAP = 0;
const RANK = 1;
const TOKENS = 2;
const PROMPT = 3;
const PIECE_TOKENS = 0;
const TOTAL = 1;
const SOURCE = 0;
const CORRECT = 1;
const STOPWORDS = ['a', 'an', 'the', 'is', 'are', 'do', 'does', 'i', 'my', 'you', 'your', 'to', 'of', 'in', 'on',
  'for', 'and', 'how', 'what', 'when', 'can', 'it', 'be', 'get'];
const NO_ANSWER = 'I do not know.';

/** The words of a text in lower case, with punctuation taken off. */
function words(text: string): string[] {
  const found: string[] = [];
  let word = '';
  for (const ch of text) {
    if ('A' <= ch && ch <= 'Z') {
      word += String.fromCharCode(ch.charCodeAt(0) + 32);
    } else if (('a' <= ch && ch <= 'z') || ('0' <= ch && ch <= '9')) {
      word += ch;
    } else if (ch === ' ' && word !== '') {
      found.push(word);
      word = '';
    }
  }
  if (word !== '') {
    found.push(word);
  }
  return found;
}

/** How many whitespace-separated words the text has. */
function tokenCount(text: string): number {
  let count = 0;
  let inside = false;
  for (const ch of text) {
    if (ch !== ' ' && !inside) {
      count++;
    }
    inside = ch !== ' ';
  }
  return count;
}

/** One chunk per sentence: the text up to and including each full stop, question mark or exclamation mark. */
function splitIntoChunks(documents: string[]): string[] {
  const chunks: string[] = [];
  for (const document of documents) {
    let sentence = '';
    for (const ch of document) {
      if (ch === ' ' && sentence === '') {
        continue;
      }
      sentence += ch;
      if (ch === '.' || ch === '?' || ch === '!') {
        chunks.push(sentence);
        sentence = '';
      }
    }
    if (sentence !== '') {
      chunks.push(sentence);
    }
  }
  return chunks;
}

/** How many different words of the question, stopwords aside, occur in the text. */
function overlap(question: string[], text: string): number {
  const textWords = words(text);
  const counted: string[] = [];
  for (const word of question) {
    if (!STOPWORDS.includes(word) && !counted.includes(word) && textWords.includes(word)) {
      counted.push(word);
    }
  }
  return counted.length;
}

/** Do the words of the phrase occur in the text, in a row? */
function contains(text: string, phrase: string): boolean {
  const haystack = words(text);
  const needle = words(phrase);
  if (needle.length === 0) {
    return false;
  }
  for (let start = 0; start < haystack.length - needle.length + 1; start++) {
    if (needle.every((word, k) => haystack[start + k] === word)) {
      return true;
    }
  }
  return false;
}

/** The k chunks that share most words with the question, best first. Chunks that share none are left out. */
function retrieve(table: TracedGrid, question: string[], chunks: string[], k: number): number[] {
  const scores: number[] = [];
  const ranked: number[] = [];
  for (let c = 0; c < chunks.length; c++) {
    scores.push(overlap(question, chunks[c]));
    table.set(c, OVERLAP, scores[c]);
    if (scores[c] === 0) {
      continue;
    }
    let place = ranked.length;
    while (place > 0 && scores[c] > scores[ranked[place - 1]]) {
      place--;
    }
    if (place < k) {
      ranked.splice(place, 0, c);
      if (ranked.length > k) {
        ranked.pop();
      }
    }
  }
  for (let position = 0; position < ranked.length; position++) {
    table.set(ranked[position], RANK, position + 1);
    table.mark(ranked[position], RANK, 'frontier');
  }
  return ranked;
}

/** Build the prompt: instructions, then retrieved chunks best first while they fit, then the question.
 *
 * The instructions and the question always go in, so their tokens are set aside first. A chunk
 * goes in whole or not at all. Returns the chunks that went in. */
function assemble(
  t: Tracer,
  table: TracedGrid,
  prompt: TracedGrid,
  instructions: string,
  question: string,
  chunks: string[],
  ranked: number[],
  budget: number,
): number[] {
  let used = tokenCount(instructions);
  let row = prompt.addRow('instructions');
  prompt.set(row, PIECE_TOKENS, used);
  prompt.set(row, TOTAL, used);
  let room = budget - used - tokenCount(question);
  t.set('room for chunks', room);
  const included: number[] = [];
  for (const c of ranked) {
    const cost = tokenCount(chunks[c]);
    table.set(c, TOKENS, cost);
    if (cost > room) {
      table.setText(c, PROMPT, 'out');
      table.mark(c, PROMPT, 'rejected');
      continue;
    }
    room -= cost;
    used += cost;
    included.push(c);
    table.setText(c, PROMPT, 'in');
    table.mark(c, PROMPT, 'done');
    row = prompt.addRow(`C${c + 1}`);
    prompt.set(row, PIECE_TOKENS, cost);
    prompt.set(row, TOTAL, used);
    t.set('room for chunks', room);
  }
  used += tokenCount(question);
  row = prompt.addRow('question');
  prompt.set(row, PIECE_TOKENS, tokenCount(question));
  prompt.set(row, TOTAL, used);
  return included;
}

/** The stand-in for a language model. It knows nothing of its own: it picks the context sentence
 * that shares most words with the question, to copy out as its answer. Returns -1 if no sentence shares any. */
function scriptedModel(context: string[], question: string): number {
  const asked = words(question);
  let best = -1;
  let bestScore = 0;
  for (let i = 0; i < context.length; i++) {
    const score = overlap(asked, context[i]);
    if (score > bestScore) {
      best = i;
      bestScore = score;
    }
  }
  return best;
}

interface Input {
  documents: string[];
  question: string;
  expected: string;
  instructions: string;
  k: number;
  budget: number;
}

export function run(input: Input, t: Tracer): void {
  const question = input.question;
  const chunks = splitIntoChunks(input.documents);
  t.legend('target', 'Holds the answer');
  t.legend('frontier', 'Retrieved');
  t.legend('done', 'In the prompt');
  t.legend('rejected', 'Left out: no room');
  t.legend('path', 'Copied as the reply');
  const table = t.table('chunks', chunks.map((chunk, c) => `C${c + 1}: ${chunk}`), ['overlap', 'rank', 'tokens', 'prompt']);
  const prompt = t.table('prompt', [], ['tokens', 'total']);
  t.set('question', question);
  t.set('k', input.k);
  t.set('token budget', input.budget);

  // Only the checker knows where the answer is; retrieval and the stand-in do not.
  let needed = -1;
  for (let c = 0; c < chunks.length; c++) {
    if (needed < 0 && contains(chunks[c], input.expected)) {
      needed = c;
      table.mark(c, OVERLAP, 'target');
    }
  }

  const ranked = retrieve(table, words(question), chunks, input.k);
  const included = assemble(t, table, prompt, input.instructions, question, chunks, ranked, input.budget);

  const choice = scriptedModel(included.map((c) => chunks[c]), question);
  const reply = choice < 0 ? NO_ANSWER : chunks[included[choice]];
  const answer = t.table('reply', [], ['source', 'correct']);
  const row = answer.addRow(reply);
  if (choice >= 0) {
    answer.setText(row, SOURCE, `C${included[choice] + 1}`);
    table.mark(included[choice], PROMPT, 'path');
  } else {
    answer.setText(row, SOURCE, '-');
  }
  const correct = choice >= 0 && contains(reply, input.expected);
  answer.setText(row, CORRECT, correct ? 'yes' : 'no');
  if (correct) {
    answer.mark(row, CORRECT, 'target');
  }

  if (correct) {
    t.note(`Grounded: the reply is copied from C${included[choice] + 1}, which is in the prompt and holds the fact`);
  } else if (needed < 0) {
    t.note('No chunk of the corpus holds the fact, so nothing retrieved could ground the reply');
  } else if (!ranked.includes(needed)) {
    t.note(`C${needed + 1} holds the fact but was not retrieved, so the reply has nothing to ground it`);
  } else if (!included.includes(needed)) {
    t.note(`C${needed + 1} was retrieved but did not fit the token budget, so the reply has nothing to ground it`);
  } else {
    t.note(`C${needed + 1} was in the prompt, but the stand-in copied another sentence that matches the question at least as well`);
  }
}
