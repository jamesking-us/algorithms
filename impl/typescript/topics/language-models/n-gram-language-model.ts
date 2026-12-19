// A bigram language model: count which token follows which, turn the counts into probabilities, and write text
// one token at a time.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

const END = 'END'; // the token that closes every sentence of the corpus, and stops generation when it is chosen

/** The tokens of a text. Here a token is a word: a stretch between spaces. */
function splitTokens(text: string): string[] {
  return text.split(' ').filter((token) => token !== '');
}

/** Add one to counts[a][b] for every token b that directly follows a token a. The sentence ends with END. */
function countBigrams(sentence: string[], vocabulary: string[], counts: TracedGrid): void {
  const tokens = [...sentence, END];
  for (let i = 0; i < tokens.length - 1; i++) {
    const row = vocabulary.indexOf(tokens[i]);
    const col = vocabulary.indexOf(tokens[i + 1]);
    counts.set(row, col, counts.value(row, col) + 1);
  }
}

/** Divide every count by the total of its row: row a becomes the chance of each token coming after a. */
function normalise(counts: TracedGrid, probabilities: TracedGrid): void {
  for (let row = 0; row < counts.rows(); row++) {
    let total = 0;
    for (let col = 0; col < counts.cols(); col++) {
      total += counts.value(row, col);
    }
    for (let col = 0; col < counts.cols(); col++) {
      if (counts.value(row, col) > 0) {
        probabilities.setReal(row, col, counts.value(row, col) / total);
      }
    }
  }
}

/** Greedy choice: the token with the largest probability in the row; the earliest of several equal. */
function mostLikely(probabilities: TracedGrid, row: number): number {
  let best = -1;
  let bestP = 0.0;
  for (let col = 0; col < probabilities.cols(); col++) {
    if (probabilities.realValue(row, col) === 0.0) {
      continue; // never seen after this token
    }
    const p = probabilities.getReal(row, col);
    if (p > bestP) {
      best = col;
      bestP = p;
    }
  }
  return best;
}

/** Sampled choice: walk along the row adding up probabilities, and stop where the total passes `draw`. */
function sample(probabilities: TracedGrid, row: number, draw: number): number {
  let chosen = -1;
  let cumulative = 0.0;
  for (let col = 0; col < probabilities.cols(); col++) {
    if (probabilities.realValue(row, col) === 0.0) {
      continue;
    }
    cumulative += probabilities.getReal(row, col);
    chosen = col;
    if (draw < cumulative) {
      break;
    }
  }
  return chosen;
}

/** Extend the prompt one token at a time until END is chosen or `maxTokens` tokens have been written.
 *
 * Each choice looks at one row of the table, the row of the last token: that token is the whole
 * context window of a bigram model. */
function generate(
  prompt: string[],
  vocabulary: string[],
  probabilities: TracedGrid,
  output: TracedGrid,
  maxTokens: number,
  greedy: boolean,
  prng: Prng,
  t: Tracer,
): string[] {
  const text = [...prompt];
  for (let i = 0; i < text.length; i++) {
    output.setText(0, i, text[i]);
    output.mark(0, i, 'visited');
  }
  for (let made = 0; made < maxTokens; made++) {
    const last = text.length - 1;
    if (!vocabulary.slice(0, probabilities.rows()).includes(text[last])) {
      output.mark(0, last, 'rejected');
      t.note(`The corpus never used ${text[last]}: the model has no counts to go on and stops`);
      return text;
    }
    const row = vocabulary.indexOf(text[last]);
    output.mark(0, last, 'active');
    let col: number;
    if (greedy) {
      col = mostLikely(probabilities, row);
    } else {
      const draw = prng.nextDouble();
      t.set('draw', draw);
      col = sample(probabilities, row, draw);
    }
    probabilities.mark(row, col, 'path');
    output.mark(0, last, last < prompt.length ? 'visited' : 'idle');
    text.push(vocabulary[col]);
    output.setText(0, last + 1, vocabulary[col]);
    t.set('tokens written', made + 1);
    if (vocabulary[col] === END) {
      output.mark(0, last + 1, 'done');
      return text;
    }
  }
  t.note(`The limit of ${maxTokens} output tokens is reached: the text is cut off without an end token`);
  return text;
}

interface Input {
  corpus: string[];
  prompt: string;
  max_tokens: number;
  mode: string;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Prompt');
  t.legend('active', 'Context: the last token');
  t.legend('path', 'Chosen');
  t.legend('done', 'End token');
  t.legend('rejected', 'Unknown token');
  const sentences = input.corpus.map((sentence) => splitTokens(sentence));
  const vocabulary: string[] = []; // every token of the corpus in the order first met, then END
  for (const sentence of sentences) {
    for (const token of sentence) {
      if (!vocabulary.includes(token)) {
        vocabulary.push(token);
      }
    }
  }
  const words = vocabulary.length;
  vocabulary.push(END);
  const prompt = splitTokens(input.prompt);
  const maxTokens = input.max_tokens;

  const counts = t.table('counts', vocabulary.slice(0, words), vocabulary);
  for (let s = 0; s < sentences.length; s++) {
    t.note(`Sentence ${s + 1}: ${sentences[s].join(' ')}`);
    countBigrams(sentences[s], vocabulary, counts);
  }
  const probabilities = t.table('probabilities', vocabulary.slice(0, words), vocabulary);
  normalise(counts, probabilities);

  const output = t.table('output', ['token'], Array.from({ length: prompt.length + maxTokens }, (_, i) => String(i + 1)));
  t.set('max output tokens', maxTokens);
  generate(prompt, vocabulary, probabilities, output, maxTokens, input.mode === 'greedy', new Prng(input.seed), t);
}
